#include <Arduino.h>
#include <SD_MMC.h>
#include <vector>
#include <string>

#include <EmbeddedML.h>
#include "WebServer.h"
#include "WebLogger.h"
#include "index_html.h"

// Increase loopTask stack size for ML workloads
// Might require more space, but constrained by memory intensive webserver.
// If app crashes, disable the webserver and increase the stack here
SET_LOOP_TASK_STACK_SIZE(192 * 1024);

// SD card pins
#define SD_MMC_CMD 38
#define SD_MMC_CLK 39
#define SD_MMC_D0  40

// Training config
#define NUM_TRAIN_CHUNKS 5
#define NUM_IMAGES_PER_TRAIN_CHUNK 2000
#define NUM_TEST_CHUNKS 1
#define NUM_IMAGES_PER_TEST_CHUNK 2000
#define BATCH_SIZE 100
#define EPOCHS 5
#define RETRAIN true
#define EARLY_STOPPING true
#define EARLY_STOPPING_TARGET_LOSS 0.075

const char* ssid = "fedora";
const char* password = "12345678";

// File paths
std::vector<std::string> train_image_files = {
    "/mnist_chunks/train_images_chunk0.bin",
    "/mnist_chunks/train_images_chunk1.bin",
    "/mnist_chunks/train_images_chunk2.bin",
    "/mnist_chunks/train_images_chunk3.bin",
    "/mnist_chunks/train_images_chunk4.bin"
};
std::vector<std::string> train_label_files = {
    "/mnist_chunks/train_labels_chunk0.bin",
    "/mnist_chunks/train_labels_chunk1.bin",
    "/mnist_chunks/train_labels_chunk2.bin",
    "/mnist_chunks/train_labels_chunk3.bin",
    "/mnist_chunks/train_labels_chunk4.bin"
};
std::vector<std::string> test_image_files = {
    "/mnist_chunks/test_images_chunk0.bin"
};
std::vector<std::string> test_label_files = {
    "/mnist_chunks/test_labels_chunk0.bin"
};

// Global objects
MNISTModel* model = nullptr;
SDCardDataset<uint8_t, uint8_t>* train_ds = nullptr;
SDCardDataset<uint8_t, uint8_t>* test_ds = nullptr;

WebServer webServer;
WebLogger* webLogger = nullptr;

// ---------------- State Machine ----------------
enum class TaskState { IDLE, TRAINING, TESTING, INFERENCING };
TaskState currentState = TaskState::IDLE;

enum class PendingAction { NONE, TRAIN, TEST, INFER };
volatile PendingAction pendingAction = PendingAction::NONE;

// ---------------- Logger ----------------
void serial_web_printf_sink(const char* fmt, va_list args) {
  // Check if fmt is a plain string (no format specifiers except literal %)
  bool isPlain = true;
  for (const char* p = fmt; *p; ++p) {
    if (*p == '%') {
      if (*(p + 1) == '%') {
        ++p; // Skip the second % (literal %)
      } else if (*(p + 1) != '\0' && strchr("diouxXeEfFgGaAcspnz", *(p + 1))) {
        isPlain = false; // Found a format specifier (e.g., %d, %s, %zu)
        break;
      }
    }
  }

  if (isPlain) {
    // Plain string, output directly
    Serial.print(fmt);
    if (webLogger) {
      webLogger->log(String(fmt));
    }
  } else {
    // Formatted string, use vsnprintf
    char buffer[512];
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    Serial.printf("%s", buffer);
    if (webLogger) {
      webLogger->log(String(buffer));
    }
  }
}

void logWaitingPrompt() {
  LOG_INFO("Click Train/Test on web interface or type 'train'/'test' in serial. For inference, use web interface.");
}

// ---------------- Actions ----------------
void handleTrainRequest() {
  if (currentState != TaskState::IDLE) {
    LOG_WARN("Training blocked: another task is running.");
    return;
  }
  pendingAction = PendingAction::TRAIN;
  LOG_INFO("Train request queued.");
}

void handleTestRequest() {
  if (currentState != TaskState::IDLE) {
    LOG_WARN("Testing blocked: another task is running.");
    return;
  }
  pendingAction = PendingAction::TEST;
  LOG_INFO("Test request queued.");
}

void handleInferRequest() {
  if (currentState != TaskState::IDLE) {
    LOG_WARN("Inference blocked: another task is running.");
    return;
  }
  if (!webServer.imageValid) {
    LOG_WARN("Inference blocked: no valid image uploaded.");
    return;
  }
  pendingAction = PendingAction::INFER;
  LOG_INFO("Infer request queued.");
}

// ---------------- Setup ----------------
void setup() {
  Serial.begin(115200);
  while (!Serial);

  webLogger = new WebLogger(webServer.ws);
  webServer.addAction("Train", handleTrainRequest);
  webServer.addAction("Test", handleTestRequest);
  webServer.addAction("Infer", handleInferRequest);
  webServer.begin(ssid, password, html, webLogger->getLoggerUI(), webLogger);

  configTime(0, 0, "pool.ntp.org", "time.nist.gov");  // set timezone offset later if needed
  LOG_INFO("WiFi Connected: %s", WiFi.localIP().toString());

  set_log_sink(serial_web_printf_sink);
  set_log_level(LOG_LEVEL_INFO);
  LOG_INFO("Logger initialized at level %d", get_log_level());

  SD_MMC.setPins(SD_MMC_CLK, SD_MMC_CMD, SD_MMC_D0);
  if (!SD_MMC.begin("/sdcard", true, true, SDMMC_FREQ_DEFAULT, 5)) {
    LOG_ERROR("Card Mount Failed");
    while (1);
  }

  if (!psramInit()) {
    LOG_ERROR("PSRAM init failed");
    while (1);
  }

  if (!SPIFFS.begin(false)) {
    LOG_ERROR("SPIFFS Mount Failed, continuing with current parameters");
  }

  // Dataset config
  DatasetConfig db_cfg;
  db_cfg.input_shape = {1, 28, 28};
  db_cfg.label_shape = {1};
  db_cfg.alloc_strategy = AllocationStrategy::Lazy;
  db_cfg.end_policy = BatchEndPolicy::DropLast;
  db_cfg.allocator_fn = ps_malloc;
  db_cfg.free_fn = free;

  train_ds = new SDCardDataset<uint8_t, uint8_t>(db_cfg, train_image_files, train_label_files, new SDMMCFileAdapter());
  train_ds->set_transform(normalize);

  test_ds = new SDCardDataset<uint8_t, uint8_t>(db_cfg, test_image_files, test_label_files, new SDMMCFileAdapter());
  test_ds->set_transform(normalize);

  ModelConfig model_cfg;
  model_cfg.input_shape = {1, 28, 28};
  model_cfg.output_shape = {1};
  model_cfg.allocator_fn = ps_malloc;
  model_cfg.free_fn = free;

  model = new MNISTModel(model_cfg, "/params.bin", new SPIFFSFileAdapter());
  model->init();

  LOG_INFO("Model initialized.");
  logWaitingPrompt();
}

// ---------------- Loop ----------------
void loop() {
  webServer.handle();

  // Handle serial commands -> also queue
  if (Serial.available() > 0) {
    String cmd = Serial.readString();
    cmd.trim();
    if (cmd.equalsIgnoreCase("train")) {
      handleTrainRequest();
    } else if (cmd.equalsIgnoreCase("test")) {
      handleTestRequest();
    }
  }

  // Process pending actions in loop context
  if (pendingAction != PendingAction::NONE) {
    if (pendingAction == PendingAction::TRAIN) {
      currentState = TaskState::TRAINING;
      LOG_INFO("Training started...");
      train_ds->reset();
      model->train(*train_ds,
                   NUM_TRAIN_CHUNKS * NUM_IMAGES_PER_TRAIN_CHUNK,
                   BATCH_SIZE, EPOCHS, RETRAIN,
                   EARLY_STOPPING, EARLY_STOPPING_TARGET_LOSS);
      currentState = TaskState::IDLE;
      logWaitingPrompt();
    } else if (pendingAction == PendingAction::TEST) {
      currentState = TaskState::TESTING;
      LOG_INFO("Testing started...");
      test_ds->reset();
      model->test(*test_ds, NUM_TEST_CHUNKS * NUM_IMAGES_PER_TEST_CHUNK);
      currentState = TaskState::IDLE;
      logWaitingPrompt();
    } else if (pendingAction == PendingAction::INFER) {
      currentState = TaskState::INFERENCING;
      LOG_INFO("Inference started...");
      if (!webServer.imageValid) {
        LOG_WARN("Inference aborted: no valid image uploaded.");
        currentState = TaskState::IDLE;
        pendingAction = PendingAction::NONE;
        logWaitingPrompt();
        return;
      }
      float normalizedInput[INPUT_CHANNELS * INPUT_HEIGHT * INPUT_WIDTH];
      normalize(webServer.imageData.data(), nullptr, normalizedInput, nullptr, 1);
      LOG_DEBUG("imageData size: %u", webServer.imageData.size());
      uint32_t predictedClass = model->infer(normalizedInput);
      LOG_INFO("Inference completed. Predicted class: %u", predictedClass);
      currentState = TaskState::IDLE;
      logWaitingPrompt();
    }
    pendingAction = PendingAction::NONE;  // clear after processing
  }
}

// ---------------- Normalize ----------------
void normalize(const void* raw_input, const void* raw_label,
               void* dst_input, void* dst_label,
               size_t batch_size) {
  const uint8_t* in_u8  = reinterpret_cast<const uint8_t*>(raw_input);
  float* in_f32 = reinterpret_cast<float*>(dst_input);

  for (size_t i = 0; i < batch_size * INPUT_CHANNELS * INPUT_HEIGHT * INPUT_WIDTH; ++i) {
    in_f32[i] = static_cast<float>(in_u8[i]) / 255.0f;
  }

  if (raw_label && dst_label) {
    const uint8_t* lbl_u8  = reinterpret_cast<const uint8_t*>(raw_label);
    uint32_t* lbl_u32 = reinterpret_cast<uint32_t*>(dst_label);
    for (size_t i = 0; i < batch_size; ++i) {
      lbl_u32[i] = static_cast<uint32_t>(lbl_u8[i]);
    }
  }
}
