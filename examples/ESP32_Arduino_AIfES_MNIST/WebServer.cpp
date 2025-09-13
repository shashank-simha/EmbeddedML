#include "WebServer.h"
#include "WebLogger.h"

// --- Simple BMP validation (28x28, 24-bit) ---
bool WebServer::isValidBMP(const uint8_t* data, size_t len) {
  if (len < 54) return false; // Minimum BMP header size
  if (data[0] != 'B' || data[1] != 'M') return false; // Signature check

  uint32_t width = *(uint32_t*)&data[18];
  int32_t height = *(int32_t*)&data[22]; // Handle top-down BMPs
  uint16_t bpp = *(uint16_t*)&data[28];
  uint32_t biSize = *(uint32_t*)&data[14]; // DIB header size
  uint32_t biClrUsed = *(uint32_t*)&data[46]; // Palette size

  const size_t WIDTH = 28;
  const size_t HEIGHT = 28;
  const size_t ROW_SIZE = ((WIDTH * 1 + 3) / 4) * 4;
  size_t pixelOffset = biSize + (biClrUsed ? biClrUsed * 4 : 0);

  if (biSize != 40 || (biClrUsed != 0 && biClrUsed != 256) || len < pixelOffset + ROW_SIZE * HEIGHT) return false;

  return (width == 28 && (height == 28 || height == -28) && bpp == 8);
}

WebServer::WebServer()
  : server(80), ws("/ws"), logger(nullptr), imageValid(false) // initialize valid flag
{}

void WebServer::begin(const char* ssid, const char* password, const char* html, const String& loggerUI, WebLogger* logger) {
  this->logger = logger;
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Connecting to WiFi...");
    if (logger) logger->log("Connecting to WiFi...");
  }

  ws.onEvent([this](AsyncWebSocket *s, AsyncWebSocketClient *c, AwsEventType t, void *a, uint8_t *d, size_t l) { onWsEvent(s, c, t, a, d, l); });
  server.addHandler(&ws);

  server.on("/", HTTP_GET, [html, loggerUI](AsyncWebServerRequest *request) {
    String page = String(html);
    page.replace("</body>", loggerUI + "</body>");
    request->send(200, "text/html", page);
  });

  server.on("/upload", HTTP_POST, [this, logger](AsyncWebServerRequest *request) {
    Serial.println("Upload completed");
    if (logger) logger->log("Upload completed");
    request->send(200, "text/plain", "Upload complete");
  }, [this](auto* r, auto f, auto i, auto* d, auto l, auto fin) { handleUpload(r, f, i, d, l, fin); });

  server.on("/image", HTTP_GET, [this, logger](AsyncWebServerRequest *request) {
    if (!imageData.empty()) {
      request->send_P(200, "image/bmp", imageData.data(), imageData.size());
    } else {
      Serial.println("No image available");
      if (logger) logger->log("No image available");
      request->send(404, "text/plain", "No image available");
    }
  });

  server.on("/action", HTTP_GET, [this](AsyncWebServerRequest *request) {
    if (request->hasParam("name")) {
      String name = request->getParam("name")->value();
      if (actionCallbacks.count(name)) {
        actionCallbacks[name]();
      }
    }
    request->send(200, "text/plain", "OK");
  });

  server.begin();
}

void WebServer::addAction(const String& name, void (*callback)()) {
  actionCallbacks[name] = callback;
}

void WebServer::handle() {
  ws.cleanupClients();
}

void WebServer::onWsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len) {
  if (type == WS_EVT_CONNECT && logger) {
    Serial.println("WebSocket client connected");
    logger->log("WebSocket client connected");
  } else if (type == WS_EVT_DISCONNECT && logger) {
    Serial.println("WebSocket client disconnected");
    logger->log("WebSocket client disconnected");
  }
}

void WebServer::handleUpload(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final) {
  static std::vector<uint8_t> tempBuffer;
  if (!index) {
    tempBuffer.clear();
    Serial.println("UploadStart: " + filename);
    if (logger) logger->log("UploadStart: " + filename);
  }

  tempBuffer.insert(tempBuffer.end(), data, data + len);

  if (final) {
    if (isValidBMP(tempBuffer.data(), tempBuffer.size())) {
    const size_t HEADER_SIZE = 54;
    const size_t WIDTH = 28;
    const size_t HEIGHT = 28;
    const size_t ROW_SIZE = ((WIDTH * 1 + 3) / 4) * 4;

    imageData.clear();
    imageData.reserve(WIDTH * HEIGHT);

    const uint8_t* bmpData = tempBuffer.data();
    uint32_t biClrUsed = *(uint32_t*)&bmpData[46]; // Palette size
    size_t pixelOffset = HEADER_SIZE + (biClrUsed ? biClrUsed * 4 : 0);
    const uint8_t* bmpPixels = bmpData + pixelOffset;

    // Log for debugging
    Serial.printf("biClrUsed: %u, pixelOffset: %u, First 5 pixels: %u %u %u %u %u\n",
                  biClrUsed, pixelOffset, bmpPixels[0], bmpPixels[1], bmpPixels[2], bmpPixels[3], bmpPixels[4]);

    // Copy pixels in top-down order to match raw binary
    int32_t height = *(int32_t*)&bmpData[22];
    bool isBottomUp = height > 0;
    for (int y = 0; y < HEIGHT; y++) {
      int bmpY = isBottomUp ? (HEIGHT - 1 - y) : y; // Flip if bottom-up
      const uint8_t* rowStart = bmpPixels + bmpY * ROW_SIZE;
      for (int x = 0; x < WIDTH; x++) {
        uint8_t intensity = rowStart[x];
        imageData.push_back(intensity);
      }
    }

    // Verify imageData size
    if (imageData.size() != WIDTH * HEIGHT) {
      imageData.clear();
      imageValid = false;
      Serial.printf("Invalid imageData size: %u (expected 784)\n", imageData.size());
      if (logger) logger->log("Invalid imageData size!");
      return;
    }

    imageValid = true;
    Serial.println("Valid 28x28 BMP uploaded, size: " + String(imageData.size()) + " bytes");
    if (logger) logger->log("Valid 28x28 BMP uploaded, size: " + String(imageData.size()) + " bytes");
  } else {
    imageData.clear();
    imageValid = false;
    Serial.println("Invalid BMP uploaded!");
    if (logger) logger->log("Invalid BMP uploaded!");
  }
    tempBuffer.clear();
  }
}
