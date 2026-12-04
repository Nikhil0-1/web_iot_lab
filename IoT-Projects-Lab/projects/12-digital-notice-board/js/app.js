/**
 * Project 12: Digital Notice Board - Application Controller
 * Integrates Simulation mode and dynamic IP-based Hardware OLED takeover.
 */

let currentMode = 'sim';
let espClient = null;
let noticeHistory = [];

document.addEventListener('DOMContentLoaded', () => {
  NoticeBoard12Sim.init();

  const ipInput = document.getElementById('hw-ip-input');
  if (ipInput && window.UniversalHubManager) {
    const saved = UniversalHubManager.getProjectIp('12');
    if (saved) ipInput.value = saved;
  }
});

function setMode(mode) {
  currentMode = mode;
  const btnSim = document.getElementById('mode-btn-sim');
  const btnHw = document.getElementById('mode-btn-hw');
  const statusPill = document.getElementById('status-pill');
  const statusText = document.getElementById('status-text');

  if (btnSim) btnSim.classList.toggle('active', mode === 'sim');
  if (btnHw) btnHw.classList.toggle('active', mode === 'hw');

  if (mode === 'sim') {
    if (espClient) {
      espClient.stopPolling();
    }
    NoticeBoard12Sim.setDeviceStatus('SIM', 'VIRTUAL');
    if (statusPill) statusPill.className = 'status-pill status-ok';
    if (statusText) statusText.textContent = 'Simulating';
  } else {
    const isConnected = espClient && espClient.state === 'CONNECTED';
    if (statusPill) {
      statusPill.className = isConnected ? 'status-pill status-ok' : 'status-pill status-warn';
    }
    if (statusText) {
      statusText.textContent = isConnected ? 'HW Connected' : 'Hardware Standby';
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
      badge.style.background = '#dcfce7';
      badge.style.color = '#15803d';
    } else if (state === 'CONNECTING' || state === 'RECONNECTING' || state === 'DISCOVERING') {
      badge.style.background = '#fef3c7';
      badge.style.color = '#b45309';
    } else if (state === 'ERROR') {
      badge.style.background = '#ffe4e6';
      badge.style.color = '#be123c';
    } else {
      badge.style.background = '#f1f5f9';
      badge.style.color = '#475569';
    }
  }

  const isActive = state === 'CONNECTED' || state === 'CONNECTING' || state === 'RECONNECTING';
  if (btnConn) btnConn.disabled = isActive;
  if (btnDisc) btnDisc.disabled = !isActive;
  if (btnRecon) btnRecon.disabled = !espClient;
}

function createClient(ip) {
  const errMsg = document.getElementById('hw-error-msg');
  const lastSeen = document.getElementById('hw-last-seen');
  const statusPill = document.getElementById('status-pill');
  const statusText = document.getElementById('status-text');

  return new ESP8266Client({
    baseUrl: ip,
    expectedProjectId: '12-digital-notice-board',
    projectName: 'Digital Notice Board',
    pollIntervalMs: 2000,
    timeoutMs: 4000,
    onData: (data) => {
      if (lastSeen) lastSeen.textContent = `Live OLED Linked: ${new Date().toLocaleTimeString()}`;
      let changed = false;
      if (data && data.active_message && document.activeElement !== document.getElementById('notice-input')) {
        if (data.active_message !== NoticeBoard12Sim.message) {
          NoticeBoard12Sim.message = data.active_message;
          const inp = document.getElementById('notice-input');
          if (inp) inp.value = data.active_message;
          changed = true;
        }
      }
      if (data && typeof data.scroll_speed === 'number' && data.scroll_speed !== NoticeBoard12Sim.scrollSpeed) {
        NoticeBoard12Sim.scrollSpeed = data.scroll_speed;
        changed = true;
      }
      if (data && typeof data.font_size === 'number' && data.font_size !== NoticeBoard12Sim.fontSize) {
        NoticeBoard12Sim.fontSize = data.font_size;
        changed = true;
      }
      if (data && data.align && data.align !== NoticeBoard12Sim.align) {
        NoticeBoard12Sim.align = data.align;
        changed = true;
      }
      if (changed) NoticeBoard12Sim.recalculateMetrics();
    },
    onStateChange: (state, detail) => {
      updateConnectionButtons(state);
      if (currentMode === 'hw') {
        if (state === 'CONNECTED') {
          if (statusPill) statusPill.className = 'status-pill status-ok';
          if (statusText) statusText.textContent = 'HW Connected';
        } else if (state === 'CONNECTING' || state === 'RECONNECTING' || state === 'DISCOVERING') {
          if (statusPill) statusPill.className = 'status-pill status-warn';
          if (statusText) statusText.textContent = state;
        } else if (state === 'DISCONNECTED') {
          if (statusPill) statusPill.className = 'status-pill status-warn';
          if (statusText) statusText.textContent = 'Disconnected';
        } else {
          if (statusPill) statusPill.className = 'status-pill status-danger';
          if (statusText) statusText.textContent = 'HW Error';
        }
      }
      if (detail && lastSeen && state !== 'CONNECTED') {
        lastSeen.textContent = detail;
      }
    },
    onError: (err) => {
      if (errMsg) {
        errMsg.textContent = err.message;
        errMsg.style.display = 'block';
      }
    }
  });
}

async function hwTestConnection() {
  const ipInput = document.getElementById('hw-ip-input');
  const errMsg = document.getElementById('hw-error-msg');
  const lastSeen = document.getElementById('hw-last-seen');
  const ip = ipInput ? ipInput.value.trim() : '';

  if (!ip) {
    if (window.CommonUI) CommonUI.toast('Enter the ESP device IP address first.', 'warning');
    return;
  }

  if (errMsg) errMsg.style.display = 'none';
  if (lastSeen) lastSeen.textContent = `Testing connection to ${ip}…`;

  const probe = new ESP8266Client({ baseUrl: ip, expectedProjectId: '12-digital-notice-board', timeoutMs: 3500 });
  const res = await probe.testConnection({ selectProject: false });
  if (res.success) {
    if (lastSeen) lastSeen.textContent = `Reachable: ${res.device?.deviceId || 'ESP'} (${res.device?.ip || ip})`;
    if (window.CommonUI) CommonUI.toast(`Device reachable at ${ip}`, 'success');
  } else {
    if (errMsg) {
      errMsg.textContent = res.error;
      errMsg.style.display = 'block';
    }
    if (lastSeen) lastSeen.textContent = 'Connection test failed.';
  }
}

async function hwConnect() {
  const ipInput = document.getElementById('hw-ip-input');
  const errMsg = document.getElementById('hw-error-msg');
  const ip = ipInput ? ipInput.value.trim() : '';

  if (!ip) {
    if (window.CommonUI) CommonUI.toast('Please enter the ESP device IP address.', 'warning');
    return;
  }

  if (window.UniversalHubManager) {
    UniversalHubManager.setProjectIp('12', ip);
  }

  if (errMsg) errMsg.style.display = 'none';
  if (espClient) espClient.stopPolling();

  setMode('hw');
  espClient = createClient(ip);
  updateConnectionButtons('CONNECTING');

  const res = await espClient.testConnection({ selectProject: true });
  if (res.success) {
    const activeIp = (res.device && res.device.ip) ? res.device.ip : ip;
    NoticeBoard12Sim.setDeviceStatus('LIVE', activeIp);
    const initialMsg = (document.getElementById('notice-input')?.value || NoticeBoard12Sim.message || '').trim();
    if (initialMsg) {
      NoticeBoard12Sim.setMessage(initialMsg);
      await espClient.sendCommand({
        projectId: 12,
        message: initialMsg,
        speed: NoticeBoard12Sim.scrollSpeed,
        fontSize: NoticeBoard12Sim.fontSize,
        align: NoticeBoard12Sim.align
      }).catch(() => {});
    }
    espClient.startPolling();
    if (window.CommonUI) CommonUI.toast(`OLED switched to Project 12 on ${activeIp}!`, 'success');
  } else {
    updateConnectionButtons('ERROR');
    if (errMsg) {
      errMsg.textContent = res.error;
      errMsg.style.display = 'block';
    }
  }
}

async function hwReconnect() {
  if (!espClient) return hwConnect();
  const errMsg = document.getElementById('hw-error-msg');
  if (errMsg) errMsg.style.display = 'none';
  setMode('hw');
  await espClient.testConnection({ selectProject: true });
  if (espClient.state === 'CONNECTED') {
    espClient.startPolling();
  }
}

function hwDisconnect() {
  if (espClient) {
    espClient.stopPolling();
  }
  NoticeBoard12Sim.setDeviceStatus('SIM', 'VIRTUAL');
  updateConnectionButtons('DISCONNECTED');
  const lastSeen = document.getElementById('hw-last-seen');
  if (lastSeen) lastSeen.textContent = 'Disconnected. ESP OLED returned to Waiting screen.';
  if (window.CommonUI) CommonUI.toast('Disconnected from hardware OLED.', 'info');
}

async function broadcastMessage() {
  const input = document.getElementById('notice-input');
  const text = input ? input.value.trim() : '';

  if (!text) {
    if (window.CommonUI) CommonUI.toast('Please enter a notice message before sending.', 'warning');
    return;
  }

  if (currentMode === 'sim') {
    NoticeBoard12Sim.setMessage(text);
    logNoticeEvent(text, 'Simulation OLED');
    if (window.CommonUI) CommonUI.toast('Updated simulated Project 12 OLED!', 'success');
    return;
  }

  if (!espClient || espClient.state !== 'CONNECTED') {
    if (window.CommonUI) CommonUI.toast('Connect to your ESP device IP first.', 'error');
    return;
  }

  const btn = document.getElementById('btn-send-notice');
  try {
    if (btn) { btn.disabled = true; btn.textContent = 'Sending…'; }
    const res = await espClient.sendCommand({
      projectId: 12,
      message: text,
      speed: NoticeBoard12Sim.scrollSpeed,
      fontSize: NoticeBoard12Sim.fontSize,
      align: NoticeBoard12Sim.align
    });
    if (res && res.success) {
      NoticeBoard12Sim.setMessage(text);
      logNoticeEvent(text, 'Hardware OLED');
      if (window.CommonUI) CommonUI.toast('Notice updated on physical OLED!', 'success');
    } else {
      throw new Error((res && res.error) || 'Failed to update notice');
    }
  } catch (err) {
    if (window.CommonUI) CommonUI.toast(`OLED Update Failed: ${err.message}`, 'error');
  } finally {
    if (btn) { btn.disabled = false; btn.textContent = 'Update OLED'; }
  }
}

function updateDisplaySettings() {
  const sizeSelect = document.getElementById('font-size-select');
  const speedSelect = document.getElementById('scroll-speed-select');
  const alignSelect = document.getElementById('align-select');
  const badge = document.getElementById('marquee-badge');

  if (sizeSelect) NoticeBoard12Sim.fontSize = parseInt(sizeSelect.value, 10);
  if (speedSelect) {
    NoticeBoard12Sim.scrollSpeed = parseInt(speedSelect.value, 10);
    if (badge) {
      badge.textContent = NoticeBoard12Sim.scrollSpeed === 0 ? 'Static Display' : 'Marquee Active';
    }
  }
  if (alignSelect) NoticeBoard12Sim.align = alignSelect.value;

  NoticeBoard12Sim.recalculateMetrics();

  if (currentMode === 'hw' && espClient && espClient.state === 'CONNECTED') {
    espClient.sendCommand({
      projectId: 12,
      speed: NoticeBoard12Sim.scrollSpeed,
      fontSize: NoticeBoard12Sim.fontSize,
      align: NoticeBoard12Sim.align
    }).catch(err => console.warn('Display settings sync failed:', err.message));
  }
}

function applyPreset(text) {
  const input = document.getElementById('notice-input');
  if (input) input.value = text;
  broadcastMessage();
}

function logNoticeEvent(text, channel) {
  const time = new Date().toLocaleTimeString();
  noticeHistory.unshift({ time, text, channel });
  if (noticeHistory.length > 20) noticeHistory.pop();

  const container = document.getElementById('notice-history-list');
  if (!container) return;

  container.innerHTML = noticeHistory.map(e => `
    <div class="event-item" style="padding:6px 0;border-bottom:1px solid var(--border-subtle);font-size:0.8rem;">
      <div style="display:flex;justify-content:space-between;margin-bottom:2px;">
        <span class="meta-text" style="font-family:monospace;font-size:0.75rem;">[${e.time}]</span>
        <span class="badge" style="font-size:0.68rem;padding:1px 6px;">${e.channel}</span>
      </div>
      <strong>Notice:</strong> <span>${e.text}</span>
    </div>
  `).join('');
}

function clearNoticeHistory() {
  noticeHistory = [];
  const container = document.getElementById('notice-history-list');
  if (container) container.innerHTML = '<div class="event-empty">No notices dispatched yet.</div>';
}
