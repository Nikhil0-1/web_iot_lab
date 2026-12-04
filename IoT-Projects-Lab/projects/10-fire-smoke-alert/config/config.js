/**
 * Project 10: Fire & Smoke Alert Configuration
 */
const FireSmoke10Config = {
  projectId: '10-fire-smoke-alert',
  projectNumber: 10,
  projectName: 'Fire & Smoke Alert',
  sensorType: 'Flame Phototransistor + MQ-2 Smoke Sensor',
  defaultDeviceIp: '192.168.4.1',
  pollIntervalMs: 1200,
  connectionTimeoutMs: 4000,
  defaultThresholdPpm: 300
};

if (typeof window !== 'undefined') window.FireSmoke10Config = FireSmoke10Config;
if (typeof module !== 'undefined' && module.exports) module.exports = FireSmoke10Config;
