/**
 * Project 10 — Water Flow Meter Configuration
 */
const WaterFlowConfig = {
  projectId: 'water-flow-meter',
  projectNumber: 10,
  projectName: 'Water Flow Meter',
  sensorType: 'YF-S201 Hall-Effect Flow Sensor',

  defaultDeviceIp: '192.168.4.1',
  pollIntervalMs: 1200,
  connectionTimeoutMs: 4000,

  // YF-S201 Specs: Pulse frequency (Hz) = K * Flow rate (L/min)
  calibrationFactor: 7.5,

  // Thresholds (L/min)
  thresholds: {
    zeroFlowMax: 0.1,
    lowFlowMax: 4.0,
    nominalFlowMax: 15.0
  },

  chartMaxPoints: 50
};

if (typeof window !== 'undefined') {
  window.WaterFlowConfig = WaterFlowConfig;
}
if (typeof module !== 'undefined' && module.exports) {
  module.exports = WaterFlowConfig;
}
