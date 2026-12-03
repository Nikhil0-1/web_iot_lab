/**
 * Project 29 — Water Flow Meter Configuration
 */
const WaterFlow29Config = {
  projectId: '29-water-flow-meter',
  projectNumber: 29,
  projectName: 'Water Flow Meter',
  sensorType: 'YF-S201 Hall-Effect Flow Sensor',
  defaultDeviceIp: '192.168.4.1',
  pollIntervalMs: 1200,
  connectionTimeoutMs: 4000,
  calibrationFactor: 7.5, // pulses per second per L/min
  thresholds: {
    zeroFlowMax: 0.1,
    lowFlowMax: 4.0,
    nominalFlowMax: 15.0
  },
  chartMaxPoints: 50
};

if (typeof window !== 'undefined') window.WaterFlow29Config = WaterFlow29Config;
if (typeof module !== 'undefined' && module.exports) module.exports = WaterFlow29Config;
