/**
 * Project 10: Fire & Smoke Alert Hardware Adapter
 * Strictly refuses to fabricate smoke/flame readings on fault or disconnected state.
 */
class FireSmoke10Hardware {
  constructor(config, onDataCallback, onStateChangeCallback, onErrorCallback) {
    this.config = config || window.FireSmoke10Config;
    this.client = new ESP8266Client({
      expectedProjectId: this.config.projectId,
      projectNumber: 10,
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
    const smokeVal = r ? (r.smokePpm ?? r.smoke_ppm ?? r.gasPpm ?? r.gas_ppm ?? null) : null;
    const flameVal = r ? (r.flameDetected ?? r.flame_detected ?? false) : false;
    const status = (raw && (raw.sensorStatus || raw.health)) ? String(raw.sensorStatus || raw.health).toLowerCase() : 'ok';

    if (!r || status === 'fault' || status === 'disconnected' || status === 'error' || smokeVal === null) {
      if (this.onData) {
        this.onData({
          mode: 'hardware',
          sensorStatus: 'fault',
          errorMessage: (raw && raw.errorMessage) || 'Flame / MQ-2 sensor disconnected or invalid response',
          smokePpm: null,
          flameDetected: Boolean(flameVal)
        });
      }
      return;
    }

    if (this.onData) {
      this.onData({
        mode: 'hardware',
        sensorStatus: 'ok',
        smokePpm: Math.round(Number(smokeVal)),
        flameDetected: Boolean(flameVal),
        alarmActive: Boolean(r.alarmActive ?? (Number(smokeVal) >= this.config.defaultThresholdPpm || flameVal))
      });
    }
  }
}

if (typeof window !== 'undefined') window.FireSmoke10Hardware = FireSmoke10Hardware;
if (typeof module !== 'undefined' && module.exports) module.exports = FireSmoke10Hardware;
