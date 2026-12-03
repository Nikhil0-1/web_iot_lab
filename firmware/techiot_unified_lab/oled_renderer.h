#ifndef OLED_RENDERER_H
#define OLED_RENDERER_H

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "config.h"
#include "project_registry.h"
#include "sensor_drivers.h"

enum OledDisplayState : uint8_t {
  OLED_STATE_BOOT = 0,
  OLED_STATE_WIFI_CONNECTING,
  OLED_STATE_WIFI_DISCONNECTED,
  OLED_STATE_RECONNECTING,
  OLED_STATE_IP_SPLASH,
  OLED_STATE_WAITING,
  OLED_STATE_ACTIVE_PROJECT,
  OLED_STATE_DISCONNECTED,
  OLED_STATE_SENSOR_ERROR
};

class OledRenderer {
public:
  OledRenderer();
  bool begin();
  void update();

  // State Transitions
  void showBootAnimation();
  void showWifiConnecting(const String& ssid, uint8_t step);
  void showWifiDisconnected();
  void showReconnecting();
  void showIpSplash(const String& ip, bool isSta);
  void setWaitingScreen(const String& ip, bool isSta);
  void setActiveProject(uint8_t projectNum);
  void showDashboardDisconnected();
  void notifyNoticeChanged();

  void setNetworkInfo(const String& ip, bool isSta);
  OledDisplayState getState() const { return _state; }
  bool isReady() const { return _ready; }

private:
  void renderFrame();
  void drawHeader(const char* rightBadge);
  void drawFooter();

  // Screen Renderers
  void renderWaitingScreen();
  void renderDisconnectedScreen();
  void renderSensorErrorScreen(const ProjectMeta* meta);
  void renderActiveProjectScreen();

  // Dedicated Project Animations (Bounded box x: 88..126, y: 14..50)
  void drawProjectAnimation(ProjectAnimType animType, uint8_t frame);
  void renderNoticeBoardBody(uint8_t projectNum);
  void recalcNoticeMetrics();

  Adafruit_SSD1306 _display;
  bool _ready;
  OledDisplayState _state;
  uint8_t _activeProject;
  String _ipAddress;
  bool _isStation;

  unsigned long _stateEnterMs;
  unsigned long _lastDrawMs;
  uint8_t _animFrame;

  // Marquee state for P12 & P35
  int _noticeX;
  int _noticeMeasuredW;
  bool _noticeIsLong;
  unsigned long _lastMarqueeMs;
};

extern OledRenderer oledRenderer;

#endif // OLED_RENDERER_H
