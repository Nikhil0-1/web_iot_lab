/**
 * Tech IoT Warriors — ESP8266 / ESP32 Smart Lab Networking Client & Hub Manager
 * Handles dynamic IP connectivity, exclusive OLED project selection, heartbeat keepalive,
 * session conflict protection, graceful disconnect on tab close, and rich error diagnostics.
 */

const PROJECT_SLUG_TO_NUM = {
  'terrascan-x-elite': 1, '01-terrascan-x-elite': 1,
  'rainwatch-ai': 2, '02-rainwatch-ai': 2,
  'terraiq': 3, '03-terraiq': 3,
  'atmos-ai': 4, '04-atmos-ai': 4,
  'smart-air-quality-monitor': 5, '05-smart-air-quality-monitor': 5,
  'gas-leakage-detector': 6, '06-gas-leakage-detector': 6,
  'ldr-light-intensity-monitor': 7, '07-ldr-light-intensity-monitor': 7,
  'digital-thermometer': 8, '08-digital-thermometer': 8,
  'water-level-monitor': 9, '09-water-level-monitor': 9,
  'water-flow-meter': 10, '10-water-flow-meter': 10,
  'tds-water-quality-monitor': 11, '11-tds-water-quality-monitor': 11,
  'digital-notice-board': 12, '12-digital-notice-board': 12,
  'plant-watering': 13, 'automatic-plant-watering': 13, '13-automatic-plant-watering': 13,
  'water-tank': 14, 'smart-water-tank-controller': 14, '14-smart-water-tank-controller': 14,
  'street-light': 15, 'smart-street-light': 15, '15-smart-street-light': 15,
  'home-automation': 16, 'wifi-home-automation': 16, '16-wifi-home-automation': 16,
  'fan-controller': 17, 'fan-speed-controller': 17, '17-fan-speed-controller': 17,
  'smart-exhaust-fan': 18, '18-smart-exhaust-fan': 18,
  'automatic-door': 19, 'automatic-door-controller': 19, '19-automatic-door-controller': 19,
  'servo-control': 20, 'servo-motor-web-control': 20, '20-servo-motor-web-control': 20,
  'dc-motor-control': 21, 'dc-motor-control-panel': 21, '21-dc-motor-control-panel': 21,
  'stepper-control': 22, 'stepper-motor-controller': 22, '22-stepper-motor-controller': 22,
  'relay-dashboard': 23, 'relay-control-dashboard': 23, '23-relay-control-dashboard': 23,
  'greenhouse-automation': 24, 'smart-greenhouse-automation': 24, '24-smart-greenhouse-automation': 24,
  '25-smart-parking-assistant': 25,
  '26-rfid-attendance-system': 26,
  '27-rfid-door-access': 27,
  '28-smart-dustbin': 28,
  '29-water-flow-meter': 29,
  '30-intrusion-detection-alarm': 30,
  '31-visitor-counter': 31,
  '32-smart-energy-meter': 32,
  '33-battery-voltage-monitor': 33,
  '34-solar-panel-monitor': 34,
  '35-digital-notice-board': 35,
  '36-smart-room-occupancy': 36
};

function getTabClientId() {
  if (typeof sessionStorage !== 'undefined') {
    let cid = sessionStorage.getItem('tiw_tab_client_id');
    if (!cid) {
      cid = 'tab_' + Math.random().toString(36).slice(2, 10) + '_' + Date.now().toString(36);
      sessionStorage.setItem('tiw_tab_client_id', cid);
    }
    return cid;
  }
  return 'node_' + Math.random().toString(36).slice(2, 10);
}

function resolveProjectNumber(projectId) {
  if (!projectId) return 0;
  const raw = String(projectId).trim().toLowerCase();
  if (/^\d{1,2}$/.test(raw)) {
    const n = parseInt(raw, 10);
    return (n >= 1 && n <= 36) ? n : 0;
  }
  if (PROJECT_SLUG_TO_NUM[raw]) return PROJECT_SLUG_TO_NUM[raw];
  const m = raw.match(/^(\d{1,2})-/);
  if (m) {
    const n = parseInt(m[1], 10);
    if (n >= 1 && n <= 36) return n;
  }
  return 0;
}

class ESP8266Client {
  constructor(options = {}) {
    this.expectedProjectId = options.expectedProjectId || '';
    this.projectNumber = options.projectNumber || resolveProjectNumber(this.expectedProjectId);
    this.projectName = options.projectName || '';
    this.clientId = options.clientId || getTabClientId();
    this.pollIntervalMs = options.pollIntervalMs || 1500;
    this.timeoutMs = options.timeoutMs || 3500;
    this.maxRetries = options.maxRetries || 3;

    this.onData = options.onData || (() => {});
    this.onStateChange = options.onStateChange || (() => {});
    this.onError = options.onError || (() => {});

    // State Machine: 'DISCONNECTED' | 'DISCOVERING' | 'CONNECTING' | 'CONNECTED' | 'RECONNECTING' | 'ERROR'
    this.state = 'DISCONNECTED';
    this.isPolling = false;
    this.hasOledClaim = false;
    this.pollTimer = null;
    this.activeController = null;
    this.retryCount = 0;
    this.lastSuccessfulReading = null;
    this.lastSuccessfulResponseTime = null;
    this.deviceInfo = null;
    this._lastCommandTime = 0;
    this._pageHideBound = null;

    this.setBaseUrl(options.baseUrl || '192.168.4.1');
    if (typeof window !== 'undefined') {
      window._activeEspClient = this;
    }
  }

  setBaseUrl(url) {
    if (!url || typeof url !== 'string') {
      url = '192.168.4.1';
    }
    let clean = url.trim();
    if (!clean.startsWith('http://') && !clean.startsWith('https://')) {
      clean = 'http://' + clean;
    }
    if (clean.endsWith('/')) {
      clean = clean.slice(0, -1);
    }
    this.baseUrl = clean;
  }

  _setState(newState, detail = '') {
    if (this.state !== newState) {
      this.state = newState;
      this.onStateChange(this.state, detail);
    }
  }

  _diagnoseFetchError(err, endpoint) {
    if (err && err.name === 'AbortError') {
      return `Connection timed out after ${this.timeoutMs}ms. Verify that ESP is powered on, Wi-Fi is active, and reachable at ${this.baseUrl}.`;
    }

    const isHttps = typeof window !== 'undefined' && window.location && window.location.protocol === 'https:';
    const isTargetHttp = this.baseUrl.startsWith('http://');
    if (isHttps && isTargetHttp) {
      return `Mixed Content Blocked: Browser prevents HTTPS pages from connecting to local HTTP device (${this.baseUrl}). Run 'node lab-server.js' and open http://localhost:3000 instead.`;
    }

    const isFileOrigin = typeof window !== 'undefined' && window.location && window.location.protocol === 'file:';
    if (isFileOrigin) {
      return `Local File Origin Restriction: Opening from file:// blocks LAN fetch to ${this.baseUrl}${endpoint}. Start 'node lab-server.js' (http://localhost:3000) and verify computer & ESP share the same Wi-Fi/AP subnet.`;
    }

    const rawMsg = (err && err.message) ? err.message : 'Failed to fetch';
    return `Cannot reach ${this.baseUrl}${endpoint} (${rawMsg}). Check device IP, Wi-Fi/AP subnet, and power.`;
  }

  async _fetchWithTimeout(endpoint, options = {}, timeoutMs = this.timeoutMs) {
    const controller = new AbortController();
    this.activeController = controller;
    const timer = setTimeout(() => controller.abort(), timeoutMs);

    try {
      const url = `${this.baseUrl}${endpoint}`;
      const fetchOpts = {
        method: options.method || 'GET',
        headers: {
          'Accept': 'application/json',
          ...(options.headers || {})
        },
        signal: controller.signal,
        mode: 'cors'
      };

      if (options.body) {
        fetchOpts.body = options.body;
      }

      const response = await fetch(url, fetchOpts);
      clearTimeout(timer);
      this.activeController = null;

      if (!response.ok) {
        let errDetail = `HTTP ${response.status}: ${response.statusText}`;
        try {
          const errJson = await response.json();
          if (errJson && errJson.error) errDetail = errJson.error;
        } catch (_) {}
        throw new Error(errDetail);
      }

      this.lastSuccessfulResponseTime = Date.now();
      return await response.json();
    } catch (err) {
      clearTimeout(timer);
      this.activeController = null;
      const diagnosed = this._diagnoseFetchError(err, endpoint);
      const enrichedErr = new Error(diagnosed);
      enrichedErr.originalError = err;
      throw enrichedErr;
    }
  }

  _bindUnloadRelease() {
    if (typeof window === 'undefined' || this._pageHideBound) return;
    this._pageHideBound = () => {
      if (this.hasOledClaim && typeof navigator !== 'undefined' && navigator.sendBeacon) {
        const payload = JSON.stringify({
          projectId: this.expectedProjectId || String(this.projectNumber),
          projectNumber: this.projectNumber,
          clientId: this.clientId
        });
        navigator.sendBeacon(`${this.baseUrl}/api/project/disconnect`, new Blob([payload], { type: 'application/json' }));
      }
    };
    window.addEventListener('pagehide', this._pageHideBound);
  }

  async _selectProjectOnDevice() {
    if (!this.expectedProjectId && !this.projectNumber) return;
    try {
      const res = await this._fetchWithTimeout('/api/project/select', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({
          projectId: this.expectedProjectId || String(this.projectNumber),
          projectNumber: this.projectNumber,
          projectName: this.projectName,
          clientId: this.clientId
        })
      });
      if (res && res.success) {
        this.hasOledClaim = true;
        this._bindUnloadRelease();
      }
    } catch (err) {
      // Non-fatal on older standalone sketches without /api/project/select
      console.warn('[ESP8266Client] /api/project/select fallback:', err.message);
    }
  }

  async _releaseProjectOnDevice() {
    if (!this.hasOledClaim) return;
    this.hasOledClaim = false;
    try {
      await fetch(`${this.baseUrl}/api/project/disconnect`, {
        method: 'POST',
        mode: 'cors',
        keepalive: true,
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({
          projectId: this.expectedProjectId || String(this.projectNumber),
          projectNumber: this.projectNumber,
          clientId: this.clientId
        })
      });
    } catch (_) {}
  }

  // Test connection, verify device identity, and optionally select project on OLED
  async testConnection(opts = { selectProject: true }) {
    this._setState('CONNECTING', `Connecting to ${this.baseUrl}…`);
    try {
      const health = await this._fetchWithTimeout('/api/health');
      if (!health || (health.status !== 'ok' && health.status !== 'estop')) {
        throw new Error(`Device reported abnormal health status: ${health ? health.status : 'empty'}`);
      }

      const device = await this._fetchWithTimeout('/api/device');
      this.deviceInfo = device;

      if (this.expectedProjectId) {
        const expected = String(this.expectedProjectId).toLowerCase();
        const numStr = this.projectNumber ? String(this.projectNumber).padStart(2, '0') : '';
        let matches = false;

        if (device.supportsAllProjects === true) {
          matches = true;
        } else if (Array.isArray(device.supportedProjects)) {
          matches = device.supportedProjects.some(p => {
            const str = String(p).toLowerCase();
            return str === expected || str.includes(expected) || expected.includes(str) ||
              (numStr && (str === numStr || str === String(this.projectNumber) || str.startsWith(numStr + '-')));
          });
        } else if (device.projectId) {
          const pid = String(device.projectId).toLowerCase();
          matches = (pid === expected || pid.includes(expected) || expected.includes(pid));
        } else {
          matches = true;
        }

        if (!matches) {
          throw new Error(`Connected device (${device.deviceId || 'ESP'}) does not support project '${this.expectedProjectId}'`);
        }
      }

      if (opts && opts.selectProject !== false && (this.expectedProjectId || this.projectNumber)) {
        await this._selectProjectOnDevice();
      }

      this._setState('CONNECTED', `Connected to ${device.deviceId || 'ESP Smart Lab'}`);
      return { success: true, device, health };
    } catch (err) {
      this._setState('ERROR', err.message);
      this.onError(err);
      return { success: false, error: err.message };
    }
  }

  // Send actuator, display, or calibration command
  async sendCommand(cmdObj) {
    if (this.state !== 'CONNECTED' && this.state !== 'RECONNECTING') {
      throw new Error(`Cannot send command: Device is currently ${this.state}.`);
    }

    const now = Date.now();
    if (now - this._lastCommandTime < 150) {
      throw new Error('Rate limit: Please wait a moment between commands.');
    }
    this._lastCommandTime = now;

    const payload = {
      ...(this.expectedProjectId ? { project_id: this.expectedProjectId } : {}),
      ...(this.projectNumber ? { projectId: this.projectNumber } : {}),
      clientId: this.clientId,
      ...cmdObj
    };

    return await this._fetchWithTimeout('/api/command', {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json',
        'Accept': 'application/json'
      },
      body: JSON.stringify(payload)
    });
  }

  // Start polling /api/readings
  async startPolling() {
    if (this.isPolling) return;
    this.isPolling = true;
    this.retryCount = 0;

    if (this.state !== 'CONNECTED') {
      const connectionTest = await this.testConnection({ selectProject: true });
      if (!connectionTest.success) {
        this._scheduleNextPoll(true);
        return;
      }
    } else if (!this.hasOledClaim) {
      await this._selectProjectOnDevice();
    }

    this._poll();
  }

  stopPolling(options = { sendDisconnect: true }) {
    this.isPolling = false;
    if (this.pollTimer) {
      clearTimeout(this.pollTimer);
      this.pollTimer = null;
    }
    if (this.activeController) {
      try { this.activeController.abort(); } catch (_) {}
      this.activeController = null;
    }
    if (!options || options.sendDisconnect !== false) {
      this._releaseProjectOnDevice();
    }
    this._setState('DISCONNECTED', 'Disconnected from hardware');
  }

  async _poll() {
    if (!this.isPolling) return;

    try {
      const projQuery = this.projectNumber || this.expectedProjectId;
      const endpoint = projQuery
        ? `/api/readings?project=${encodeURIComponent(projQuery)}&clientId=${encodeURIComponent(this.clientId)}`
        : `/api/readings?clientId=${encodeURIComponent(this.clientId)}`;
      const data = await this._fetchWithTimeout(endpoint);

      if (!this.isPolling) return;

      if (!data || typeof data !== 'object') {
        throw new Error('Received invalid non-JSON telemetry response');
      }

      if (data.sessionConflict) {
        this.hasOledClaim = false;
        this.stopPolling({ sendDisconnect: false });
        const conflictErr = new Error(data.error || `OLED is currently active for Project ${data.activeProject}. Click Connect to switch OLED to this project.`);
        this._setState('DISCONNECTED', conflictErr.message);
        this.onError(conflictErr);
        return;
      }

      this.lastSuccessfulReading = new Date();
      this.retryCount = 0;
      this._setState('CONNECTED', 'Streaming live hardware telemetry');

      if (this.onData) {
        this.onData(data);
      }

      this._scheduleNextPoll(false);
    } catch (err) {
      if (!this.isPolling) return;

      this.retryCount++;
      const nextState = this.retryCount <= this.maxRetries ? 'RECONNECTING' : 'ERROR';
      this._setState(nextState, `Reading failure: ${err.message} (attempt ${this.retryCount})`);
      this.onError(err);

      this._scheduleNextPoll(true);
    }
  }

  _scheduleNextPoll(isError = false) {
    if (!this.isPolling) return;
    if (this.pollTimer) {
      clearTimeout(this.pollTimer);
      this.pollTimer = null;
    }

    let delay = this.pollIntervalMs;
    if (isError) {
      delay = Math.min(8000, Math.max(1500, this.pollIntervalMs * Math.pow(1.5, Math.min(this.retryCount, 4))));
    }

    this.pollTimer = setTimeout(() => {
      this._poll();
    }, delay);
  }
}

// Universal Hub & Unified Smart Lab IP storage helper
class UniversalHubManager {
  static getUnifiedIp() {
    if (typeof localStorage !== 'undefined') {
      return localStorage.getItem('tech_iot_unified_ip') || '';
    }
    return '';
  }

  static setUnifiedIp(ip) {
    if (typeof localStorage !== 'undefined' && ip) {
      localStorage.setItem('tech_iot_unified_ip', ip.trim());
    }
  }

  static getProjectIp(projectId) {
    if (typeof localStorage !== 'undefined') {
      const num = resolveProjectNumber(projectId);
      const specific = num ? localStorage.getItem(`tech_iot_p${num}_ip`) : null;
      const unified = this.getUnifiedIp();
      if (specific) return specific;
      if (unified) return unified;
      if (num >= 1 && num <= 12) return this.getDeviceAIp();
      if (num >= 13 && num <= 24) return this.getDeviceBIp();
      if (num >= 25 && num <= 36) return this.getDeviceCIp();
    }
    return '192.168.4.1';
  }

  static setProjectIp(projectId, ip) {
    if (typeof localStorage !== 'undefined' && ip) {
      const clean = ip.trim();
      const num = resolveProjectNumber(projectId);
      if (num) localStorage.setItem(`tech_iot_p${num}_ip`, clean);
      this.setUnifiedIp(clean);
    }
  }

  static getDeviceAIp() {
    if (typeof localStorage !== 'undefined') {
      return localStorage.getItem('tech_iot_deviceA_ip') ||
             localStorage.getItem('tech_iot_device1_ip') ||
             this.getUnifiedIp() || '192.168.4.1';
    }
    return '192.168.4.1';
  }

  static setDeviceAIp(ip) {
    if (typeof localStorage !== 'undefined' && ip) {
      const clean = ip.trim();
      localStorage.setItem('tech_iot_deviceA_ip', clean);
      localStorage.setItem('tech_iot_device1_ip', clean);
      this.setUnifiedIp(clean);
    }
  }

  static getDeviceBIp() {
    if (typeof localStorage !== 'undefined') {
      return localStorage.getItem('tech_iot_deviceB_ip') ||
             localStorage.getItem('tech_iot_device2_ip') ||
             this.getUnifiedIp() || '192.168.4.2';
    }
    return '192.168.4.2';
  }

  static setDeviceBIp(ip) {
    if (typeof localStorage !== 'undefined' && ip) {
      const clean = ip.trim();
      localStorage.setItem('tech_iot_deviceB_ip', clean);
      localStorage.setItem('tech_iot_device2_ip', clean);
      this.setUnifiedIp(clean);
    }
  }

  static getDeviceCIp() {
    if (typeof localStorage !== 'undefined') {
      return localStorage.getItem('tech_iot_deviceC_ip') ||
             localStorage.getItem('tech_iot_device3_ip') ||
             this.getUnifiedIp() || '192.168.4.3';
    }
    return '192.168.4.3';
  }

  static setDeviceCIp(ip) {
    if (typeof localStorage !== 'undefined' && ip) {
      const clean = ip.trim();
      localStorage.setItem('tech_iot_deviceC_ip', clean);
      localStorage.setItem('tech_iot_device3_ip', clean);
      this.setUnifiedIp(clean);
    }
  }

  static getDevice1Ip() { return this.getDeviceAIp(); }
  static setDevice1Ip(ip) { this.setDeviceAIp(ip); }
  static getDevice2Ip() { return this.getDeviceBIp(); }
  static setDevice2Ip(ip) { this.setDeviceBIp(ip); }
  static getDevice3Ip() { return this.getDeviceCIp(); }
  static setDevice3Ip(ip) { this.setDeviceCIp(ip); }

  static getDeviceForProject(projectId) {
    const num = resolveProjectNumber(projectId) || parseInt(projectId, 10);
    if (!isNaN(num)) {
      if (num >= 1 && num <= 12) {
        return { group: 'A', id: 'esp8266-sensors-hub-01', name: 'Device A — Sensors Hub', ip: this.getDeviceAIp() };
      }
      if (num >= 13 && num <= 24) {
        return { group: 'B', id: 'esp8266-automation-hub-02', name: 'Device B — Automation Hub', ip: this.getDeviceBIp() };
      }
      if (num >= 25 && num <= 36) {
        return { group: 'C', id: 'esp8266-smart-systems-hub-03', name: 'Device C — Smart Systems Hub', ip: this.getDeviceCIp() };
      }
    }
    return { group: 'A', id: 'esp8266-sensors-hub-01', name: 'Device A — Sensors Hub', ip: this.getDeviceAIp() };
  }
}

if (typeof window !== 'undefined') {
  window.ESP8266Client = ESP8266Client;
  window.UniversalHubManager = UniversalHubManager;
  window.resolveProjectNumber = resolveProjectNumber;

  if (typeof document !== 'undefined' && document.addEventListener) {
    document.addEventListener('DOMContentLoaded', () => {
      const m = (window.location.pathname || '').match(/\/projects\/(\d{2})-/);
      if (!m) return;
      const projNum = m[1];
      const ipInput = document.getElementById('hw-ip-input') ||
                      document.getElementById('hw-device-ip') ||
                      document.getElementById('device-ip-input') ||
                      document.getElementById('hw-ip');
      if (ipInput) {
        const saved = UniversalHubManager.getProjectIp(projNum);
        if (saved && saved !== '192.168.4.1' && saved !== '192.168.4.2' && saved !== '192.168.4.3') {
          ipInput.value = saved;
        }
        ipInput.addEventListener('change', () => {
          if (ipInput.value.trim()) UniversalHubManager.setProjectIp(projNum, ipInput.value.trim());
        });
      }

      // Inject Disconnect & Reconnect bar if project lacks explicit buttons (e.g. P13-P28, P30-P36)
      if (!document.getElementById('btn-disconnect-hw') && !document.getElementById('btn-hw-disconnect') && ipInput) {
        const container = ipInput.closest('.card, #hw-connection-panel, #hw-controls-panel, #hw-controls-card') || ipInput.parentElement;
        if (container && !document.getElementById('tiw-oled-control-bar')) {
          const bar = document.createElement('div');
          bar.id = 'tiw-oled-control-bar';
          bar.style.cssText = 'display:flex;gap:8px;flex-wrap:wrap;margin-top:8px;align-items:center;';
          bar.innerHTML = `
            <button type="button" id="tiw-btn-reconnect" class="btn btn-sm btn-subtle">Reconnect</button>
            <button type="button" id="tiw-btn-disconnect" class="btn btn-sm btn-subtle">Disconnect OLED</button>
            <span id="tiw-oled-badge" style="font-size:0.72rem;font-family:monospace;color:#64748b;">OLED Sync Ready</span>
          `;
          container.appendChild(bar);

          document.getElementById('tiw-btn-disconnect').addEventListener('click', () => {
            if (window._activeEspClient) {
              window._activeEspClient.stopPolling();
              document.getElementById('tiw-oled-badge').textContent = 'OLED Released (Waiting)';
              if (window.CommonUI) CommonUI.toast('Disconnected. ESP OLED returned to Waiting screen.', 'info');
            }
          });
          document.getElementById('tiw-btn-reconnect').addEventListener('click', () => {
            const val = ipInput.value.trim();
            if (val) UniversalHubManager.setProjectIp(projNum, val);
            if (window._activeEspClient) {
              window._activeEspClient.setBaseUrl(val || window._activeEspClient.baseUrl);
              window._activeEspClient.stopPolling({ sendDisconnect: false });
              window._activeEspClient.startPolling();
              document.getElementById('tiw-oled-badge').textContent = 'Reconnecting OLED...';
            } else if (typeof window.hwConnect === 'function') {
              window.hwConnect();
            }
          });
        }
      }
    });
  }
}
if (typeof module !== 'undefined' && module.exports) {
  module.exports = { ESP8266Client, UniversalHubManager, resolveProjectNumber };
}
