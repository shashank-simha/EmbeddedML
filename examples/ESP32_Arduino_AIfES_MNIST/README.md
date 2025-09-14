# MNIST Classifier on ESP32 with EmbeddedML and AIfES

## 1. Description
This project implements an **MNIST digit classifier** on the ESP32 using the [EmbeddedML library](https://github.com/shashank-simha/EmbeddedML/)'s wrapper around [AIfES](https://aifes.ai/). It enables **on-device training and inference** of a compact convolutional neural network (CNN) for handwritten digit recognition. The ESP32 processes a subset (10,000 samples) of the MNIST dataset, with weights saved for reuse.

The dataset is pre-processed into binary chunks stored on an SD card, loaded into PSRAM for training and inference. A **web server** allows remote monitoring, inference, and interaction via a browser. Host-side utilities generate datasets, parameters, and test images.

Key aspects:
- EmbeddedML simplifies AIfES integration
- On-device training and inference
- Web server for remote access
- Updated utilities for dataset and parameter handling

---

## 2. Requirements
- **Hardware (tested on ESP32-S3)**
  - ESP32-S3 module with:
    - **8MB Flash** (SPIFFS enabled)
    - **8MB PSRAM**
    - **SD card slot** (onboard/external)
    - **Wi-Fi** for web server
  - **Minimum Hardware**
    - **4MB Flash** (SPIFFS enabled)
    - **4MB PSRAM**
    - **SD card** (~20MB free)
  - **Notes**
    - SD card stores dataset chunks and parameters.
    - PSRAM handles batch buffers and model weights.
    - Wi-Fi required for web server functionality.

## 3. Folder Structure
```
├── ESP32_Arduino_AIfES_MNIST.ino  # Main Arduino sketch
├── index_html.h                   # Web interface HTML
├── utils/
│   ├── generate_dataset.py        # Generate MNIST binary chunks
│   ├── generate_params_bin.py     # Export pretrained parameters
│   ├── generate_test_bmps.py      # Create test BMP images
│   ├── test_params_bin.py         # Validate parameter dumps
├── WebLogger.cpp                  # Logging for web server
├── WebLogger.h                    # WebLogger header
├── WebServer.cpp                  # Web server implementation
└── WebServer.h                    # WebServer header
```

---

## 4. Model Structure
The CNN is optimized for embedded systems, wrapped by EmbeddedML for AIfES.

| #  | Layer      | Details / Parameters                           | Output Shape        |
|----|------------|-----------------------------------------------|---------------------|
| 1  | **Input**  | Shape: `[1, 1, 28, 28]`                       | `[1, 1, 28, 28]`    |
| 2  | **Conv2D** | Filters: 4, Kernel: (3×3), Stride: (1,1)      | `[1, 4, 28, 28]`    |
| 3  | **ReLU**   | Activation                                    | `[1, 4, 28, 28]`    |
| 4  | **MaxPool**| Pool: (2×2), Stride: (2,2)                   | `[1, 4, 14, 14]`    |
| 5  | **Conv2D** | Filters: 8, Kernel: (3×3), Stride: (1,1)      | `[1, 8, 14, 14]`    |
| 6  | **ReLU**   | Activation                                    | `[1, 8, 14, 14]`    |
| 7  | **MaxPool**| Pool: (2×2), Stride: (2,2)                   | `[1, 8, 7, 7]`      |
| 8  | **Flatten**| Reshape                                       | `[1, 392]`          |
| 9  | **Dense**  | Neurons: 32                                   | `[1, 32]`           |
| 10 | **ReLU**   | Activation                                    | `[1, 32]`           |
| 11 | **Dense**  | Neurons: 10                                   | `[1, 10]`           |
| 12 | **Softmax**| Classification output                         | `[1, 10]`           |

**Note**: Uses NCHW ordering (Channel axis: 1).

---

## 5. Usage

### Dataset Preparation
- Generate binary chunks (5 training chunks, 1 test chunk, 2,000 images each):
  ```bash
  python utils/generate_dataset.py
  ```
- Copy chunks to SD card under `/mnist_chunks/`.
- **Optional**: Generate pretrained parameters for inference/testing (skips on-device training):
  ```bash
  python utils/generate_params_bin.py
  ```
- **Optional**: Validate generated `params.bin` for correctness:
  ```bash
  python utils/test_params_bin.py
  ```
- Create test BMPs for inference:
  ```bash
  python utils/generate_test_bmps.py
  ```
- **Note**: Upload `params.bin` to SPIFFS using an Arduino IDE extension (e.g., ESP32FS) or a custom sketch like `SPIFFS_Uploader` before running inference with pretrained parameters.

### Web Server Setup
- Configure Wi-Fi in `ESP32_Arduino_AIfES_MNIST.ino` (e.g., SSID, password).
- Upload sketch to ESP32.
- Access web interface via browser at ESP32’s IP address (shown in Serial Monitor).
- Features: View logs, run inference, upload parameters.

### Model API
#### Initialize Model
```cpp
bool init();
```
- Builds CNN, allocates memory, loads `params.bin` from SPIFFS.
- Returns `true` on success.

#### Run Inference
```cpp
uint32_t infer(float* input_buffer);
```
- Takes normalized `[1×28×28]` image.
- Returns predicted digit (`0–9`).

#### Test Dataset
```cpp
void test(Dataset& ds, uint32_t num_samples);
```
- Evaluates model on dataset with `num_samples`.
- Outputs accuracy via Serial/WebLogger.

#### Train Model
```cpp
void train(Dataset& ds, uint32_t num_samples, uint32_t batch_size, uint32_t num_epoch, bool retrain, bool early_stopping, float_t early_stopping_target_loss);
```
- Trains on dataset, saves weights to `params.bin`.
- `retrain`: Reinitialize parameters.
- Early stopping if target loss reached.

---

## 6. Sample Output
**Serial Output**:
```
15:15:58.723 -> [INFO] WiFi Connected: 10.42.0.46
15:15:58.723 -> [INFO] Logger initialized at level 2
15:16:00.848 -> [WARN] DatasetBase: Default transform set (identity memcpy). This only works when source and destination element types are identical (input element size = 1 bytes, label element size = 1 bytes). Provide a custom transform if type conversion (e.g., uint8 → float) is required.
15:16:00.881 -> [INFO] DatasetBase: Custom transform function set. Make sure it correctly handles your dataset’s input/label types (raw input element size = 1 bytes, raw label element size = 1 bytes).
15:16:00.912 -> [WARN] DatasetBase: Default transform set (identity memcpy). This only works when source and destination element types are identical (input element size = 1 bytes, label element size = 1 bytes). Provide a custom transform if type conversion (e.g., uint8 → float) is required.
15:16:00.912 -> [INFO] DatasetBase: Custom transform function set. Make sure it correctly handles your dataset’s input/label types (raw input element size = 1 bytes, raw label element size = 1 bytes).
15:16:00.944 -> [INFO] AIfESModel: Initializing...
15:16:00.944 -> [WARN] MNISTModel: output_shape=1 detected. Internally adjusted to 10 for MNIST classification
15:16:00.944 -> [INFO] AIfESModel: Parameter memory allocated (52968 bytes)
15:16:00.977 -> [INFO] AIfESModel: Loading model parameters from /params.bin
15:16:01.008 -> [INFO] AIfESModel: Parameters loaded successfully (52968 bytes)
15:16:01.008 -> [INFO] AIfESModel: Inference memory allocated (25088 bytes)
15:16:01.008 -> [INFO] Model initialized.
15:16:01.008 -> [INFO] Click Train/Test on web interface or type 'train'/'test' in serial. For inference, use web interface.
15:16:09.757 -> WebSocket client connected
15:16:11.398 -> [INFO] Test request queued.
15:16:11.398 -> [INFO] Testing started...
15:16:12.171 -> [INFO] SDCardDataset: Loaded chunk 0 with 2000 samples
15:16:12.171 -> [INFO] Testing 2000 samples...
15:16:12.813 -> Progress: [>                                                 ]   1% (20/2000) Samples
15:16:13.397 -> Progress: [=>                                                ]   2% (40/2000) Samples
15:16:14.014 -> Progress: [=>                                                ]   3% (60/2000) Samples
...
15:17:12.779 -> Progress: [=================================================>]  99% (1980/2000) Samples
15:17:13.363 -> Progress: [==================================================] 100% (2000/2000) Samples
15:17:13.363 -> [INFO] Accuracy: 1940/2000 (97.00%)
15:17:13.363 -> [INFO] Click Train/Test on web interface or type 'train'/'test' in serial. For inference, use web interface.
```

**Web Interface**:
- Access at `http://<ESP32_IP>` to view logs, run inference, or upload test images.

---

## 7. Key Features
- **EmbeddedML Wrapper**: Simplifies AIfES integration for model building and training.
- **Web Server**: Remote monitoring, inference, and parameter management via browser.
- **Flexible Dataset Handling**: Chunked loading from SD card, swappable dataset implementation.
- **On-Device Training/Inference**: Full pipeline on ESP32-S3, no host required.
- **Utility Scripts**: Streamlined dataset generation, parameter export, and testing.

---

## 8. TODO
- Optimize training latency (~1h45m for 10,000 samples, 5 epochs).
- Enhance web interface for real-time visualization and model updates.
- Explore hybrid training with host assistance.
- Improve memory efficiency for web server and EmbeddedML.
