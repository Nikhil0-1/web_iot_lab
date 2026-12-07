/**
 * Project 10: Fire & Smoke Alert - Application Controller
 * Integrates Simulation mode and Smart OLED Hardware takeover with zero fake readings.
 */

let currentMode = 'sim';
let hwAdapter = null;
let incidentEvents = [];
let smokeChart = null;
let smokeHistory = [];

document.addEventListener('DOMContentLoaded', () => {
  SmokeSim.init();
  if (typeof MiniTimeSeriesChart !== 'undefined') {
    smokeChart = new MiniTimeSeriesChart('#smoke-chart', {
      maxPoints: 30,
      lineColor: '#ef4444',
      fillColor: 'rgba(239, 68, 68, 0.16)',
      unit: ' PPM',
      min: 0,
      max: 800,
      precision: 0
    });
  }
  if (window.HardwareBuzzerUI) {
    HardwareBuzzerUI.attach({ containerId: 'hw-controls-panel', getHardwareFn: () => hwAdapter, projectNumber: 10 });
  }
  document.querySelectorAll('.scenario-chip').forEach((chip) => {
    chip.addEventListener('click', () => {
      document.querySelectorAll('.scenario-chip').forEach((c) => c.classList.remove('active'));
      chip.classList.add('active');
    });
  });

  const ipInput = document.getElementById('hw-ip-input');
  if (ipInput && window.UniversalHubManager) {
    const saved = UniversalHubManager.getProjectIp('10');
    if (saved) ipInput.value = saved;
  }
  updateUI();
  setInterval(() => {
    if (currentMode === 'sim' && SmokeSim.smokePpm !== null) {
      const jitter = Math.round((Math.random() - 0.5) * 4);
      const v = Math.max(0, SmokeSim.smokePpm + jitter);
      recordSmokePoint(v);
    }
  }, 1500);
});

function recordSmokePoint(val) {
  if (val === null || val === undefined || isNaN(val)) return;
  const nowStr = (typeof Utils !== 'undefined' && Utils.formatTime) ? Utils.formatTime(new Date()) : new Date().toLocaleTimeString();
  smokeHistory.push({ time: nowStr, ppm: val, flame: SmokeSim.flameDetected });
  if (smokeHistory.length > 60) smokeHistory.shift();
  if (smokeChart) smokeChart.addDataPoint(val, nowStr);
}

function exportSmokeCsv() {
  if (!smokeHistory.length) return;
  const rows = [['Time', 'Smoke_PPM', 'Flame_Detected']].concat(smokeHistory.map(r => [r.time, r.ppm, r.flame]));
  const csv = rows.map(r => r.join(',')).join('\n');
  const blob = new Blob([csv], { type: 'text/csv' });
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = 'fire_smoke_telemetry.csv';
  a.click();
}

function setMode(mode) {
  currentMode = mode;
  document.getElementById('mode-btn-sim').classList.toggle('active', mode === 'sim');
  document.getElementById('mode-btn-hw').classList.toggle('active', mode === 'hw');

  const statusPill = document.getElementById('status-pill');
  const statusText = document.getElementById('status-text');
  const simControls = document.getElementById('sim-controls');

  if (mode === 'sim') {
    if (statusPill) statusPill.className = 'status-pill status-ok';
    if (statusText) statusText.textContent = 'Simulating';
    if (simControls) simControls.style.display = 'flex';
    if (hwAdapter) hwAdapter.stop();
    SmokeSim.smokePpm = 65;
    SmokeSim.flameDetected = false;
    updateUI();
  } else {
    const connected = hwAdapter && hwAdapter.client.state === 'CONNECTED';
    if (statusPill) statusPill.className = connected ? 'status-pill status-ok' : 'status-pill status-warn';
    if (statusText) statusText.textContent = connected ? 'HW Connected' : 'Hardware Standby';
    if (simControls) simControls.style.display = 'none';
    if (!connected) {
      SmokeSim.smokePpm = null;
      SmokeSim.flameDetected = false;
      updateUI({ faultMsg: 'Connect ESP IP to read MQ-2 & Flame sensor' });
    }
  }
}

function updateConnectionButtons(state) {
  const btnConn = document.getElementById('btn-hw-connect');
  const btnRecon = document.getElementById('btn-hw-reconnect');
  const btnDisc = document.getElementById('btn-hw-disconnect');
  const badge = document.getElementById('hw-state-badge');

  if (badge) {
    badge.textContent = state;
    if (state === 'CONNECTED') {
      badge.style.background = '#dcfce7'; badge.style.color = '#15803d';
    } else if (state === 'ERROR') {
      badge.style.background = '#ffe4e6'; badge.style.color = '#be123c';
    } else if (state === 'DISCONNECTED') {
      badge.style.background = '#f1f5f9'; badge.style.color = '#475569';
    } else {
      badge.style.background = '#fef3c7'; badge.style.color = '#b45309';
    }
  }

  const isActive = state === 'CONNECTED' || state === 'CONNECTING' || state === 'RECONNECTING';
  if (btnConn) btnConn.disabled = isActive;
  if (btnDisc) btnDisc.disabled = !isActive;
  if (btnRecon) btnRecon.disabled = !hwAdapter;
}

function updateUI(opts = {}) {
  const ppm = SmokeSim.smokePpm;
  const thres = SmokeSim.thresholdPpm;
  const flame = SmokeSim.flameDetected;
  const isFault = (ppm === null || ppm === undefined);
  const isAlarm = !isFault && ((ppm >= thres) || flame);
  const isWarning = !isFault && (!isAlarm && ppm > (thres * 0.65));

  const banner = document.getElementById('emergency-banner');
  const bTitle = document.getElementById('banner-title');
  const bSub = document.getElementById('banner-sub');

  if (banner) {
    banner.className = 'stage-alert-banner';
    if (isFault) {
      banner.classList.add('warn');
      bTitle.textContent = 'HARDWARE STANDBY / SENSOR CHECK';
      bSub.textContent = opts.faultMsg || 'No live MQ-2 / Flame reading yet.';
    } else if (isAlarm) {
      banner.classList.add('danger');
      bTitle.textContent = flame ? 'EMERGENCY: OPEN FLAME DETECTED!' : 'EMERGENCY: SMOKE THRESHOLD EXCEEDED!';
      bSub.textContent = flame ? 'IR Flame transducer triggered! Active-project buzzer armed.' : 'Smoke concentration exceeded alarm limit.';
    } else if (isWarning) {
      banner.classList.add('warn');
      bTitle.textContent = 'CAUTION: ELEVATED SMOKE READINGS';
      bSub.textContent = 'Combustion aerosols approaching threshold limits.';
    } else {
      banner.classList.add('ok');
      bTitle.textContent = 'STATUS: NORMAL CONDITIONS';
      bSub.textContent = 'Smoke concentration below safety threshold. IR flame sensor clear.';
    }
  }
  if (!isFault) recordSmokePoint(ppm);

  const flameInd = document.getElementById('flame-indicator');
  if (flameInd) {
    flameInd.classList.toggle('active', flame && !isFault);
    flameInd.querySelector('span').textContent = isFault
      ? 'Optical Flame: Standby'
      : (flame ? 'Optical Flame: ACTIVE HAZARD' : 'Optical Flame: Inactive');
  }

  const valPpm = document.getElementById('val-smoke-ppm');
  const valTier = document.getElementById('val-smoke-tier');
  const valFlame = document.getElementById('val-flame-state');

  if (valPpm) valPpm.textContent = isFault ? '--' : ppm;
  if (valTier) {
    if (isFault) valTier.textContent = 'Awaiting Sensor';
    else if (ppm < 120) valTier.textContent = 'Clean Atmosphere';
    else if (ppm < 250) valTier.textContent = 'Hazy / Elevated Smoke';
    else valTier.textContent = 'Dense Toxic Smoke';
  }
  if (valFlame) {
    valFlame.textContent = isFault ? '--' : (flame ? 'FIRE DETECTED' : 'Clear');
    valFlame.style.color = isFault ? '#64748b' : (flame ? '#e11d48' : '#059669');
  }
}

function setScenario(scen) {
  if (currentMode !== 'sim') return;
  if (scen === 'clean') {
    SmokeSim.smokePpm = 60;
    SmokeSim.flameDetected = false;
    logIncident('Normal', 'Atmosphere returned to baseline clean air (60 PPM)');
  } else if (scen === 'smolder') {
    SmokeSim.smokePpm = 220;
    SmokeSim.flameDetected = false;
    logIncident('Warning', 'Smoldering aerosol smoke simulated (220 PPM)');
  } else if (scen === 'fire') {
    SmokeSim.smokePpm = 550;
    SmokeSim.flameDetected = true;
    logIncident('CRITICAL ALARM', 'Open flame & dense smoke detected (550 PPM)');
  } else if (scen === 'warmup') {
    SmokeSim.smokePpm = 45;
    SmokeSim.flameDetected = false;
    const badge = document.getElementById('warmup-badge');
    if (badge) {
      badge.textContent = 'Heater Preheating… (20s)';
      badge.style.background = '#fef3c7';
      badge.style.color = '#b45309';
      setTimeout(() => {
        badge.textContent = 'Sensor Warmed Up';
        badge.style.background = '#e0f2fe';
        badge.style.color = '#0369a1';
      }, 3000);
    }
    logIncident('Diagnostics', 'Simulated heater thermal preheat cycle');
  }
  updateUI();
}

function updateThreshold(val) {
  const thres = parseInt(val, 10);
  SmokeSim.thresholdPpm = thres;
  document.getElementById('val-threshold').textContent = val;
  document.getElementById('threshold-display').textContent = `${val} PPM`;
  updateUI();
  if (currentMode === 'hw' && hwAdapter && hwAdapter.client.state === 'CONNECTED') {
    hwAdapter.sendCommand({ smokeThreshold: thres }).catch(() => {});
  }
}

function toggleAudioAlarm() {
  SmokeSim.audioMuted = !SmokeSim.audioMuted;
  const btn = document.getElementById('audio-toggle-btn');
  if (btn) btn.textContent = SmokeSim.audioMuted ? '🔇 Siren Muted' : '🔊 Siren Enabled';
}

function logIncident(tier, text) {
  const time = new Date().toLocaleTimeString();
  incidentEvents.unshift({ time, tier, text });
  if (incidentEvents.length > 25) incidentEvents.pop();
  const container = document.getElementById('event-list');
  if (!container) return;
  container.innerHTML = incidentEvents.map(e => `
    <div class="event-item" style="padding:6px 0;border-bottom:1px solid var(--border-subtle);font-size:0.8rem;">
      <span class="meta-text" style="font-family:monospace;margin-right:6px;">[${e.time}]</span>
      <strong style="color:${e.tier.includes('ALARM') ? '#e11d48' : (e.tier.includes('Warning') ? '#d97706' : '#059669')};margin-right:6px;">${e.tier}:</strong>
      <span>${e.text}</span>
    </div>
  `).join('');
}

function clearEventLog() {
  incidentEvents = [];
  const container = document.getElementById('event-list');
  if (container) container.innerHTML = '<div class="event-empty">No hazardous events recorded.</div>';
}

function createHwAdapter(ip) {
  const errMsg = document.getElementById('hw-error-msg');
  const lastSeen = document.getElementById('hw-last-seen');
  const statusPill = document.getElementById('status-pill');
  const statusText = document.getElementById('status-text');

  return new FireSmoke10Hardware(
    window.FireSmoke10Config,
    (data) => {
      if (lastSeen) lastSeen.textContent = `Live OLED Linked: ${new Date().toLocaleTimeString()}`;
      if (data.sensorStatus === 'fault' || data.smokePpm === null) {
        SmokeSim.smokePpm = null;
        SmokeSim.flameDetected = false;
        updateUI({ faultMsg: data.errorMessage });
        return;
      }
      SmokeSim.smokePpm = data.smokePpm;
      SmokeSim.flameDetected = data.flameDetected;
      updateUI();
    },
    (state, detail) => {
      updateConnectionButtons(state);
      if (currentMode === 'hw') {
        if (state === 'CONNECTED') {
          if (statusPill) statusPill.className = 'status-pill status-ok';
          if (statusText) statusText.textContent = 'HW Connected';
        } else if (state === 'DISCONNECTED' || state === 'CONNECTING' || state === 'RECONNECTING') {
          if (statusPill) statusPill.className = 'status-pill status-warn';
          if (statusText) statusText.textContent = state;
        } else {
          if (statusPill) statusPill.className = 'status-pill status-danger';
          if (statusText) statusText.textContent = 'HW Error';
        }
      }
      if (detail && lastSeen && state !== 'CONNECTED') lastSeen.textContent = detail;
    },
    (err) => {
      if (errMsg) {
        errMsg.textContent = err.message;
        errMsg.style.display = 'block';
      }
    }
  );
}

async function hwTestConnection() {
  const ip = (document.getElementById('hw-ip-input')?.value || '').trim();
  if (!ip) return CommonUI && CommonUI.toast('Enter ESP IP first', 'warning');
  const adapter = createHwAdapter(ip);
  adapter.setDeviceIp(ip);
  const res = await adapter.testConnection({ selectProject: false });
  const lastSeen = document.getElementById('hw-last-seen');
  const errMsg = document.getElementById('hw-error-msg');
  if (res.success) {
    if (errMsg) errMsg.style.display = 'none';
    if (lastSeen) lastSeen.textContent = `Reachable: ${res.device?.deviceId || 'ESP'} (${res.device?.ip || ip})`;
    if (window.CommonUI) CommonUI.toast(`Device reachable at ${ip}`, 'success');
  } else {
    if (errMsg) { errMsg.textContent = res.error; errMsg.style.display = 'block'; }
  }
}

async function hwConnect() {
  const ip = (document.getElementById('hw-ip-input')?.value || '').trim();
  if (!ip) return CommonUI && CommonUI.toast('Please enter the ESP IP address.', 'warning');
  if (window.UniversalHubManager) UniversalHubManager.setProjectIp('10', ip);
  const errMsg = document.getElementById('hw-error-msg');
  if (errMsg) errMsg.style.display = 'none';
  if (hwAdapter) hwAdapter.stop();

  setMode('hw');
  hwAdapter = createHwAdapter(ip);
  hwAdapter.setDeviceIp(ip);
  updateConnectionButtons('CONNECTING');
  const res = await hwAdapter.testConnection({ selectProject: true });
  if (res.success) {
    await hwAdapter.start();
    await hwAdapter.sendCommand({ smokeThreshold: SmokeSim.thresholdPpm }).catch(() => {});
    if (window.CommonUI) CommonUI.toast(`OLED switched to Project 10 on ${ip}!`, 'success');
  } else {
    updateConnectionButtons('ERROR');
  }
}

async function hwReconnect() {
  if (!hwAdapter) return hwConnect();
  setMode('hw');
  await hwAdapter.start();
}

function hwDisconnect() {
  if (hwAdapter) hwAdapter.stop();
  SmokeSim.smokePpm = null;
  SmokeSim.flameDetected = false;
  updateConnectionButtons('DISCONNECTED');
  updateUI({ faultMsg: 'Disconnected. ESP OLED returned to Waiting screen.' });
}
