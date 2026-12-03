/**
 * Project 12: Digital Notice Board Config
 */
const NoticeBoard12Config = {
  projectId: '12-digital-notice-board',
  projectNumber: 12,
  projectName: 'Digital Notice Board',
  sensorType: 'SSD1306 128x64 I2C OLED Display',
  defaultDeviceIp: '192.168.4.1',
  pollIntervalMs: 2000,
  connectionTimeoutMs: 4000
};

if (typeof window !== 'undefined') window.NoticeBoard12Config = NoticeBoard12Config;
if (typeof module !== 'undefined' && module.exports) module.exports = NoticeBoard12Config;
