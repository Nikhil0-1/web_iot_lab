#ifndef WEB_SERVER_MANAGER_H
#define WEB_SERVER_MANAGER_H

#include <Arduino.h>
#if defined(ESP8266)
  #include <ESP8266WiFi.h>
  #include <ESP8266WebServer.h>
  #include <ESP8266mDNS.h>
  typedef ESP8266WebServer LabWebServer;
#elif defined(ESP32)
  #include <WiFi.h>
  #include <WebServer.h>
  #include <ESPmDNS.h>
  typedef WebServer LabWebServer;
#endif

#include "config.h"
#include "project_registry.h"
#include "sensor_drivers.h"
#include "oled_renderer.h"

class DashboardConnectionManager {
public:
  DashboardConnectionManager();
  void begin();
  void update();

  bool isStationMode() const { return _isStation; }
  String getIpAddress() const { return _activeIp; }
  uint8_t getActiveProject() const { return _activeProject; }

private:
  void connectWifi();
  void startApFallback();
  void setupRoutes();
  void sendCors();
  void handleOptions();

  void handleRoot();
  void handleHealth();
  void handleDevice();
  void handleProjectSelect();
  void handleProjectDisconnect();
  void handleReadings();
  void handleConfig();
  void handleCommand();

  // Legacy actuator route adapters for P16-P24
  void handleLegacyRelay();
  void handleLegacyAllRelays();
  void handleLegacySpeed();
  void handleLegacyControl();
  void handleLegacyDoor();
  void handleLegacyAngle();
  void handleLegacyMotor();
  void handleLegacyMove();
  void handleLegacyActuators();

  LabWebServer _server;
  bool _isStation;
  String _activeIp;
  uint8_t _activeProject;
  String _activeClientId;
  unsigned long _lastHeartbeatMs;
  unsigned long _lastWifiCheckMs;
};

extern DashboardConnectionManager connectionManager;

#endif // WEB_SERVER_MANAGER_H
