#ifndef WEB_API_H
#define WEB_API_H

#include <Arduino.h>
#if defined(ESP8266)
  #include <ESP8266WebServer.h>
  using HubWebServer = ESP8266WebServer;
#elif defined(ESP32)
  #include <WebServer.h>
  using HubWebServer = WebServer;
#endif
#include "config.h"
#include "telemetry.h"
#include "sensor_manager.h"
#include "wifi_manager.h"
#include "calibration.h"

class WebApiServer {
public:
  WebApiServer();
  void begin();
  void update();

private:
  void setupRoutes();
  void sendCorsHeaders();

  // Handlers
  void handleRoot();
  void handleHealth();
  void handleDevice();
  void handleTelemetry();
  void handleSensors();
  void handleReadings();
  void handleProjectSelect();
  void handleProjectDisconnect();
  void handleGetConfig();
  void handlePostConfig();
  void handleCommand();
  void handleNotFound();
  void handleOptions();

  HubWebServer _server;
};

extern WebApiServer webApiServer;

#endif // WEB_API_H
