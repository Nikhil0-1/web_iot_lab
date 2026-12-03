/**
 * Project 10 — Water Flow Meter Hardware Adapter
 * Strictly refuses to fabricate sensor readings on missing/malformed payloads.
 */
class WaterFlowHardware {
  constructor(config, onDataCallback, onStateChangeCallback, onErrorCallback) {
    this.config = config || window.WaterFlowConfig;

    this.client = new ESP8266Client({
      expectedProjectId: this.config.projectId,
      projectName: this.config.projectName,
      baseUrl: (typeof UniversalHubManager !== 'undefined') ? UniversalHubManager.getProjectIp('10') : this.config.defaultDeviceIp,
      pollIntervalMs: this.config.pollIntervalMs,
      timeoutMs: this.config.connectionTimeoutMs,
      onData: (raw) => this.handleData(raw),
      onStateChange: onStateChangeCallback,
      onError: onErrorCallback
    });

    this.onData = onDataCallback;
  }

  setDeviceIp(ip) { this.client.setBaseUrl(ip); }
  async testConnection(opts = { selectProject: false }) { return await this.client.testConnection(opts); }
  async start() { return await this.client.startPolling(); }
  stop() { this.client.stopPolling(); }
  async sendCommand(cmd) { return await this.client.sendCommand({ projectId: 10, ...cmd }); }

  handleData(raw) {
    const r = (raw && raw.readings) ? raw.readings : raw;
    if (!r || typeof r !== 'object' || (r.flowRateLpm === undefined && r.flow_rate_lpm === undefined)) {
      if (this.onData) {
        this.onData({
          mode: 'hardware',
          timestamp: Date.now(),
          sensorStatus: 'fault',
          errorMessage: (raw && raw.errorMessage) || 'No valid flow sensor readings returned by ESP device',
          readings: { flowRateLpm: null, totalLiters: null, pulseCount: null, frequencyHz: null, flowState: 'Sensor Missing / Fault' }
        });
      }
      return;
    }

    const sensorStatus = (raw.sensorStatus || raw.health || 'ok').toLowerCase();
    const rawLpm = r.flowRateLpm !== undefined ? r.flowRateLpm : r.flow_rate_lpm;
    const isFault = sensorStatus === 'fault' || sensorStatus === 'disconnected' || sensorStatus === 'error' || rawLpm === null;

    if (isFault) {
      if (this.onData) {
        this.onData({
          mode: 'hardware',
          deviceId: raw.deviceId || 'ESP',
          timestamp: Date.now(),
          sensorStatus: 'fault',
          errorMessage: raw.errorMessage || 'Flow sensor disconnected or fault reported by hardware',
          readings: { flowRateLpm: null, totalLiters: null, pulseCount: null, frequencyHz: null, flowState: 'Sensor Fault' }
        });
      }
      return;
    }

    const lpm = Number(rawLpm);
    const total = Number(r.totalLiters !== undefined ? r.totalLiters : (r.total_liters ?? 0));
    const pulses = Number(r.pulseCount !== undefined ? r.pulseCount : (r.pulse_count ?? 0));
    const cal = Number(r.calibrationFactor ?? this.config.calibrationFactor);
    const freqHz = r.frequencyHz !== undefined ? Number(r.frequencyHz) : Math.round(lpm * cal * 10) / 10;

    let state = 'Nominal Flow';
    if (lpm <= this.config.thresholds.zeroFlowMax) state = 'No Flow (Stopped)';
    else if (lpm <= this.config.thresholds.lowFlowMax) state = 'Low Flow Rate';
    else if (lpm > this.config.thresholds.nominalFlowMax) state = 'High Flow Rate';

    if (this.onData) {
      this.onData({
        mode: 'hardware',
        deviceId: raw.deviceId || 'ESP',
        timestamp: raw.timestamp ? raw.timestamp * 1000 : Date.now(),
        sensorStatus: 'ok',
        readings: {
          flowRateLpm: lpm,
          totalLiters: total,
          pulseCount: pulses,
          frequencyHz: freqHz,
          calibrationFactor: cal,
          flowState: state
        }
      });
    }
  }
}

if (typeof window !== 'undefined') {
  window.WaterFlowHardware = WaterFlowHardware;
}
if (typeof module !== 'undefined' && module.exports) {
  module.exports = WaterFlowHardware;
}
