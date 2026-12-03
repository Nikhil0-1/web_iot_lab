/**
 * Project 10 — Water Flow Meter Main Application
 */
class WaterFlowApp {
  constructor() {
    this.config = window.WaterFlowConfig;
    this.mode = 'simulation';
    this.unit = 'L/min';
    this.calFactor = Number(localStorage.getItem('p10_flow_cal_factor')) || this.config.calibrationFactor;
    this.history = [];

    this.chart = null;
    this.simulation = null;
    this.hardware = null;

    // Pipe Canvas
    this.canvas = document.getElementById('pipe-flow-canvas');
    this.ctx = this.canvas ? this.canvas.getContext('2d') : null;
    this.bubbles = [];
    this.rotorAngle = 0;
    this.currentFlowLpm = 8.5;

    this.dom = {
      primaryValue: document.getElementById('primary-flow-value'),
      primaryUnit: document.getElementById('primary-flow-unit'),
      unitSelect: document.getElementById('flow-unit-select'),
      statTotalLiters: document.getElementById('stat-total-liters'),
      statPulses: document.getElementById('stat-pulses'),
      statFreq: document.getElementById('stat-freq'),
      flowStatePill: document.getElementById('flow-state-pill'),
      sensorHealth: document.getElementById('sensor-health-pill'),
      readingValidity: document.getElementById('reading-validity-pill'),
      lastUpdated: document.getElementById('last-updated-text'),
      diagnosticsMsg: document.getElementById('diagnostics-msg'),
      calInput: document.getElementById('cal-factor-input'),
      calDisplay: document.getElementById('cal-factor-display'),
      formulaTag: document.getElementById('formula-tag'),
      btnApplyCal: document.getElementById('btn-apply-cal'),
      btnResetTotal: document.getElementById('btn-reset-totalizer'),
      btnStart: document.getElementById('btn-sim-start'),
      btnPause: document.getElementById('btn-sim-pause'),
      btnReset: document.getElementById('btn-sim-reset'),
      speedSelect: document.getElementById('sim-speed-select'),
      scenarioSelect: document.getElementById('sim-scenario-select'),
      flowSlider: document.getElementById('flow-override-slider'),
      sliderValLabel: document.getElementById('slider-val-label'),
      modeToggleSim: document.getElementById('mode-btn-sim'),
      modeToggleHw: document.getElementById('mode-btn-hw'),
      simControlsPanel: document.getElementById('sim-controls-panel'),
      hwControlsPanel: document.getElementById('hw-controls-panel'),
      btnExportCsv: document.getElementById('btn-export-csv'),
      hwIpInput: document.getElementById('hw-device-ip'),
      btnTestHw: document.getElementById('btn-test-hw'),
      btnConnectHw: document.getElementById('btn-connect-hw'),
      btnReconnectHw: document.getElementById('btn-reconnect-hw'),
      btnDisconnectHw: document.getElementById('btn-disconnect-hw'),
      hwTestResult: document.getElementById('hw-test-result'),
      hwStateBadge: document.getElementById('hw-state-badge')
    };
  }

  convertFlow(lpm) {
    if (lpm === null || isNaN(lpm)) return null;
    if (this.unit === 'L/hr') return lpm * 60;
    if (this.unit === 'GPM') return lpm * 0.264172;
    if (this.unit === 'mL/s') return (lpm * 1000) / 60;
    return lpm;
  }

  init() {
    this.initPipeCanvas();
    if (this.dom.calInput) this.dom.calInput.value = this.calFactor;
    this.updateCalibrationLabels();

    if (this.dom.hwIpInput && typeof UniversalHubManager !== 'undefined') {
      const saved = UniversalHubManager.getProjectIp('10');
      if (saved) this.dom.hwIpInput.value = saved;
    }

    this.chart = new MiniTimeSeriesChart('#flow-chart', {
      maxPoints: this.config.chartMaxPoints,
      lineColor: '#0d9488',
      fillColor: 'rgba(13, 148, 136, 0.15)',
      unit: ' L/min',
      min: 0,
      max: 30,
      precision: 1
    });

    this.simulation = new WaterFlowSimulation(this.config, (data) => {
      if (this.mode === 'simulation') this.updateDisplay(data);
    });
    this.simulation.setCalibrationFactor(this.calFactor);

    this.hardware = new WaterFlowHardware(
      this.config,
      (data) => {
        if (this.mode === 'hardware') this.updateDisplay(data);
      },
      (state, detail) => this.handleHwState(state, detail),
      (err) => {
        if (this.dom.hwTestResult) {
          this.dom.hwTestResult.textContent = `Error: ${err.message}`;
          this.dom.hwTestResult.style.color = '#e11d48';
        }
        CommonUI.updateStatusPill(this.dom.sensorHealth, 'HW Error', 'danger');
      }
    );

    this.bindEvents();
    this.setMode('simulation');
    this.animatePipe();
  }

  updateCalibrationLabels() {
    if (this.dom.calDisplay) this.dom.calDisplay.textContent = `${this.calFactor.toFixed(1)} Hz / L/min`;
    if (this.dom.formulaTag) this.dom.formulaTag.textContent = `Q = F / ${this.calFactor.toFixed(1)}`;
  }

  handleHwState(state, detail) {
    if (this.dom.hwStateBadge) {
      this.dom.hwStateBadge.textContent = state;
      if (state === 'CONNECTED') {
        this.dom.hwStateBadge.style.background = '#dcfce7';
        this.dom.hwStateBadge.style.color = '#15803d';
      } else if (state === 'ERROR') {
        this.dom.hwStateBadge.style.background = '#ffe4e6';
        this.dom.hwStateBadge.style.color = '#be123c';
      } else {
        this.dom.hwStateBadge.style.background = '#fef3c7';
        this.dom.hwStateBadge.style.color = '#b45309';
      }
    }

    const active = state === 'CONNECTED' || state === 'CONNECTING' || state === 'RECONNECTING';
    if (this.dom.btnConnectHw) this.dom.btnConnectHw.disabled = active;
    if (this.dom.btnDisconnectHw) this.dom.btnDisconnectHw.disabled = !active;
    if (this.dom.btnReconnectHw) this.dom.btnReconnectHw.disabled = false;

    if (this.dom.diagnosticsMsg) {
      this.dom.diagnosticsMsg.textContent = `HW ${state}${detail ? ': ' + detail : ''}`;
    }
    if (this.mode === 'hardware') {
      if (state === 'CONNECTED') CommonUI.updateStatusPill(this.dom.sensorHealth, 'HW Connected', 'ok');
      else if (state === 'CONNECTING' || state === 'RECONNECTING') CommonUI.updateStatusPill(this.dom.sensorHealth, state, 'warn');
      else CommonUI.updateStatusPill(this.dom.sensorHealth, state === 'ERROR' ? 'HW Error' : 'Disconnected', state === 'ERROR' ? 'danger' : 'warn');
    }
  }

  initPipeCanvas() {
    if (!this.canvas) return;
    const resize = () => {
      const rect = this.canvas.getBoundingClientRect();
      this.canvas.width = rect.width;
      this.canvas.height = rect.height;
    };
    resize();
    window.addEventListener('resize', Utils.debounce(resize, 150));

    this.bubbles = [];
    for (let i = 0; i < 25; i++) {
      this.bubbles.push({
        x: Math.random() * 450,
        y: 120 + (Math.random() - 0.5) * 40,
        radius: Math.random() * 3.5 + 2,
        speedMultiplier: Math.random() * 0.4 + 0.8
      });
    }
  }

  animatePipe() {
    if (this.ctx && this.canvas) {
      const { width, height } = this.canvas;
      this.ctx.clearRect(0, 0, width, height);

      const pipeY = height / 2 - 35;
      const pipeH = 70;
      this.ctx.fillStyle = 'rgba(148, 163, 184, 0.25)';
      this.ctx.fillRect(0, pipeY, width, pipeH);
      this.ctx.strokeStyle = 'rgba(15, 23, 42, 0.3)';
      this.ctx.lineWidth = 3;
      this.ctx.strokeRect(0, pipeY, width, pipeH);

      this.ctx.fillStyle = 'rgba(56, 189, 248, 0.35)';
      this.ctx.fillRect(0, pipeY + 4, width, pipeH - 8);

      const speed = (this.currentFlowLpm || 0) * 0.5;
      this.ctx.fillStyle = 'rgba(255, 255, 255, 0.75)';
      for (const b of this.bubbles) {
        b.x += speed * b.speedMultiplier;
        if (b.x > width) b.x = 0;
        const by = Math.max(pipeY + 8, Math.min(pipeY + pipeH - 8, height / 2 + (b.y - 120)));
        this.ctx.beginPath();
        this.ctx.arc(b.x, by, b.radius, 0, Math.PI * 2);
        this.ctx.fill();
      }

      const rotorX = width / 2;
      const rotorY = height / 2;
      const rotorR = 26;
      this.rotorAngle += (this.currentFlowLpm || 0) * 0.05;

      this.ctx.save();
      this.ctx.translate(rotorX, rotorY);
      this.ctx.rotate(this.rotorAngle);
      this.ctx.fillStyle = '#0d9488';
      for (let i = 0; i < 4; i++) {
        this.ctx.rotate(Math.PI / 2);
        this.ctx.fillRect(-4, -rotorR, 8, rotorR);
      }
      this.ctx.beginPath();
      this.ctx.arc(0, 0, 9, 0, Math.PI * 2);
      this.ctx.fillStyle = '#0f766e';
      this.ctx.fill();
      this.ctx.restore();
    }
    requestAnimationFrame(() => this.animatePipe());
  }

  bindEvents() {
    if (this.dom.modeToggleSim) this.dom.modeToggleSim.addEventListener('click', () => this.setMode('simulation'));
    if (this.dom.modeToggleHw) this.dom.modeToggleHw.addEventListener('click', () => this.setMode('hardware'));

    if (this.dom.unitSelect) {
      this.dom.unitSelect.addEventListener('change', (e) => {
        this.unit = e.target.value;
        if (this.dom.primaryUnit) this.dom.primaryUnit.textContent = this.unit;
      });
    }

    if (this.dom.btnApplyCal) {
      this.dom.btnApplyCal.addEventListener('click', async () => {
        const val = parseFloat(this.dom.calInput.value);
        if (isNaN(val) || val < 0.5 || val > 100) {
          CommonUI.toast('Enter a valid K-factor between 0.5 and 100', 'warning');
          return;
        }
        this.calFactor = val;
        localStorage.setItem('p10_flow_cal_factor', String(val));
        this.simulation.setCalibrationFactor(val);
        this.updateCalibrationLabels();

        if (this.mode === 'hardware' && this.hardware.client.state === 'CONNECTED') {
          try {
            await this.hardware.sendCommand({ flowCalFactor: val });
            CommonUI.toast(`Synced calibration K=${val} to ESP!`, 'success');
          } catch (err) {
            CommonUI.toast(`Failed to sync calibration: ${err.message}`, 'error');
          }
        } else {
          CommonUI.toast(`Calibration K=${val} applied`, 'success');
        }
      });
    }

    if (this.dom.btnResetTotal) {
      this.dom.btnResetTotal.addEventListener('click', async () => {
        if (this.mode === 'simulation') {
          this.simulation.resetTotalizer();
          CommonUI.toast('Simulated totalizer reset to 0 L', 'info');
        } else if (this.hardware.client.state === 'CONNECTED') {
          try {
            await this.hardware.sendCommand({ command: 'flow_reset' });
            CommonUI.toast('Hardware flow totalizer reset!', 'success');
          } catch (err) {
            CommonUI.toast(`Reset failed: ${err.message}`, 'error');
          }
        } else {
          CommonUI.toast('Connect to hardware first.', 'warning');
        }
      });
    }

    if (this.dom.btnStart) this.dom.btnStart.addEventListener('click', () => { this.simulation.start(); CommonUI.toast('Simulation resumed', 'info'); });
    if (this.dom.btnPause) this.dom.btnPause.addEventListener('click', () => { this.simulation.pause(); CommonUI.toast('Simulation paused', 'info'); });
    if (this.dom.btnReset) {
      this.dom.btnReset.addEventListener('click', () => {
        this.simulation.reset();
        this.history = [];
        this.chart.clear();
        this.simulation.start();
        CommonUI.toast('Simulation reset', 'info');
      });
    }
    if (this.dom.speedSelect) this.dom.speedSelect.addEventListener('change', (e) => this.simulation.setSpeed(parseFloat(e.target.value)));
    if (this.dom.scenarioSelect) this.dom.scenarioSelect.addEventListener('change', (e) => this.simulation.setScenario(e.target.value));
    if (this.dom.flowSlider) {
      this.dom.flowSlider.addEventListener('input', (e) => {
        const val = parseFloat(e.target.value);
        if (this.dom.sliderValLabel) this.dom.sliderValLabel.textContent = `${val.toFixed(1)} L/min`;
        this.simulation.setManualFlow(val);
      });
    }

    if (this.dom.btnExportCsv) {
      this.dom.btnExportCsv.addEventListener('click', () => {
        if (this.history.length === 0) {
          CommonUI.toast('No flow history available to export', 'warning');
          return;
        }
        const headers = ['Timestamp', 'Date_Time', 'Mode', 'Flow_Rate_Lpm', 'Total_Volume_L', 'Pulse_Count', 'Hz', 'Flow_State'];
        const rows = this.history.map(item => [
          item.timestamp,
          new Date(item.timestamp).toISOString(),
          item.mode,
          item.readings.flowRateLpm ?? '',
          item.readings.totalLiters ?? '',
          item.readings.pulseCount ?? '',
          item.readings.frequencyHz ?? '',
          item.readings.flowState
        ]);
        Utils.exportToCSV(`water_flow_p10_${Date.now()}`, headers, rows);
        CommonUI.toast('Exported Water Flow data to CSV!', 'success');
      });
    }

    if (this.dom.btnTestHw) {
      this.dom.btnTestHw.addEventListener('click', async () => {
        const ip = this.dom.hwIpInput.value.trim();
        if (!ip) return CommonUI.toast('Enter ESP IP address', 'warning');
        this.hardware.setDeviceIp(ip);
        this.dom.hwTestResult.textContent = `Testing ${ip}…`;
        const res = await this.hardware.testConnection({ selectProject: false });
        if (res.success) {
          this.dom.hwTestResult.textContent = `✓ Linked with ${res.device.deviceId || 'ESP'}`;
          this.dom.hwTestResult.style.color = '#059669';
          CommonUI.toast('Connected to YF-S201 Flow Meter!', 'success');
        } else {
          this.dom.hwTestResult.textContent = `✗ ${res.error}`;
          this.dom.hwTestResult.style.color = '#e11d48';
          CommonUI.toast(res.error, 'error');
        }
      });
    }

    if (this.dom.btnConnectHw) {
      this.dom.btnConnectHw.addEventListener('click', async () => {
        const ip = this.dom.hwIpInput.value.trim();
        if (!ip) return CommonUI.toast('Enter ESP IP address', 'warning');
        if (typeof UniversalHubManager !== 'undefined') UniversalHubManager.setProjectIp('10', ip);
        this.hardware.setDeviceIp(ip);
        this.dom.hwTestResult.textContent = `Connecting to ${ip} and switching OLED to Project 10…`;
        await this.hardware.start();
      });
    }

    if (this.dom.btnReconnectHw) {
      this.dom.btnReconnectHw.addEventListener('click', async () => {
        this.hardware.stop();
        await this.hardware.start();
      });
    }

    if (this.dom.btnDisconnectHw) {
      this.dom.btnDisconnectHw.addEventListener('click', () => {
        this.hardware.stop();
        this.clearHardwareDisplay();
        if (this.dom.hwTestResult) this.dom.hwTestResult.textContent = 'Disconnected. ESP OLED returned to Waiting screen.';
      });
    }
  }

  clearHardwareDisplay() {
    this.currentFlowLpm = 0;
    if (this.dom.primaryValue) this.dom.primaryValue.textContent = '--';
    if (this.dom.statTotalLiters) this.dom.statTotalLiters.textContent = '--';
    if (this.dom.statPulses) this.dom.statPulses.textContent = '--';
    if (this.dom.statFreq) this.dom.statFreq.textContent = '--';
  }

  setMode(newMode) {
    this.mode = newMode;
    if (newMode === 'simulation') {
      this.hardware.stop();
      if (this.dom.modeToggleSim) this.dom.modeToggleSim.classList.add('active');
      if (this.dom.modeToggleHw) this.dom.modeToggleHw.classList.remove('active');
      if (this.dom.simControlsPanel) this.dom.simControlsPanel.style.display = 'flex';
      if (this.dom.hwControlsPanel) this.dom.hwControlsPanel.style.display = 'none';
      this.simulation.start();
    } else {
      this.simulation.stop();
      this.clearHardwareDisplay();
      if (this.dom.modeToggleSim) this.dom.modeToggleSim.classList.remove('active');
      if (this.dom.modeToggleHw) this.dom.modeToggleHw.classList.add('active');
      if (this.dom.simControlsPanel) this.dom.simControlsPanel.style.display = 'none';
      if (this.dom.hwControlsPanel) this.dom.hwControlsPanel.style.display = 'block';
      CommonUI.updateStatusPill(this.dom.sensorHealth, 'Hardware Standby', 'warn');
    }
  }

  updateDisplay(data) {
    const isFault = data.sensorStatus !== 'ok' || data.readings.flowRateLpm === null;
    const lpm = data.readings.flowRateLpm;
    const total = data.readings.totalLiters;
    const pulses = data.readings.pulseCount;
    const freqHz = data.readings.frequencyHz;
    const state = data.readings.flowState;
    const now = new Date(data.timestamp);

    this.history.push(data);
    if (this.history.length > 200) this.history.shift();
    if (this.dom.lastUpdated) this.dom.lastUpdated.textContent = Utils.formatTime(now);

    if (isFault) {
      this.clearHardwareDisplay();
      CommonUI.updateStatusPill(this.dom.sensorHealth, 'Sensor Fault', 'danger');
      CommonUI.updateStatusPill(this.dom.readingValidity, 'Invalid', 'danger');
      CommonUI.updateStatusPill(this.dom.flowStatePill, 'Fault', 'danger');
      if (this.dom.diagnosticsMsg) this.dom.diagnosticsMsg.textContent = data.errorMessage || 'Sensor fault';
      return;
    }

    this.currentFlowLpm = lpm;
    const converted = this.convertFlow(lpm);
    if (this.dom.primaryValue) this.dom.primaryValue.textContent = Utils.formatNumber(converted, this.unit === 'mL/s' ? 0 : 2);
    if (this.dom.statTotalLiters) {
      this.dom.statTotalLiters.textContent = total >= 1 ? `${Utils.formatNumber(total, 2)} L` : `${Math.round(total * 1000)} mL`;
    }
    if (this.dom.statPulses) this.dom.statPulses.textContent = pulses.toLocaleString();
    if (this.dom.statFreq) this.dom.statFreq.textContent = Utils.formatNumber(freqHz ?? 0, 1);

    CommonUI.updateStatusPill(this.dom.sensorHealth, this.mode === 'hardware' ? 'HW Live' : 'YF-S201 Active', 'ok');
    CommonUI.updateStatusPill(this.dom.readingValidity, 'Valid', 'ok');

    let pillType = 'ok';
    if (lpm <= this.config.thresholds.zeroFlowMax) pillType = 'info';
    else if (lpm > this.config.thresholds.nominalFlowMax) pillType = 'warn';
    CommonUI.updateStatusPill(this.dom.flowStatePill, state, pillType);

    this.chart.addDataPoint(lpm, Utils.formatTime(now));
  }
}

document.addEventListener('DOMContentLoaded', () => {
  const app = new WaterFlowApp();
  app.init();
  window.waterFlowApp = app;
});
