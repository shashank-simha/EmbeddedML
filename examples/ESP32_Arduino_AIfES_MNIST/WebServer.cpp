#include "WebServer.h"
#include "WebLogger.h"

// --- Simple BMP validation (28x28, 24-bit) ---
bool WebServer::isValidBMP(const uint8_t* data, size_t len) {
  if (len < 54) return false; // minimum BMP header size
  if (data[0] != 'B' || data[1] != 'M') return false; // signature check

  uint32_t width  = *(uint32_t*)&data[18];
  uint32_t height = *(uint32_t*)&data[22];
  uint16_t bpp    = *(uint16_t*)&data[28];

  return (width == 28 && height == 28 && bpp == 24);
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
      imageData = std::move(tempBuffer);
      imageValid = true; // mark as valid for inference
      Serial.println("Valid 28x28 BMP uploaded, size: " + String(imageData.size()) + " bytes");
      if (logger) logger->log("Valid 28x28 BMP uploaded, size: " + String(imageData.size()) + " bytes");
    } else {
      imageData.clear();
      imageValid = false; // invalidate for inference
      Serial.println("Invalid BMP uploaded!");
      if (logger) logger->log("Invalid BMP uploaded!");
    }
    tempBuffer.clear();
  }
}
