// WebServer.h
#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <map>
#include <vector>

class WebLogger; // Forward declaration

class WebServer {
public:
  AsyncWebServer server;
  AsyncWebSocket ws;
  std::map<String, void(*)()> actionCallbacks;
  std::vector<uint8_t> imageData;   // Store raw BMP data
  bool imageValid;
  WebLogger* logger; // Add logger reference

  WebServer();
  void begin(const char* ssid, const char* password, const char* html, const String& loggerUI, WebLogger* logger);
  void addAction(const String& name, void (*callback)());
  void handle();

private:
  void onWsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len);
  void handleUpload(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final);
  bool isValidBMP(const uint8_t* data, size_t len); // Helper for validation
};

#endif
