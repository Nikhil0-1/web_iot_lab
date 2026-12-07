/* ==========================================================================
   Tech IoT Warriors — Active-Project Hardware Buzzer UI Helper
   Binds buzzer mute/unmute/test buttons cleanly to ESP32/ESP8266 REST API.
   ========================================================================== */
(function () {
  function attachBuzzerWidget(opts) {
    const { containerId, getHardwareFn, projectNumber } = opts || {};
    const host = document.getElementById(containerId || 'hw-controls-panel');
    if (!host || host.querySelector('.buzzer-control-strip')) return;

    const strip = document.createElement('div');
    strip.className = 'buzzer-control-strip';
    strip.innerHTML = `
      <div class="buzzer-label">
        <span>&#128276; Active Project Buzzer (P${String(projectNumber || '').padStart(2, '0')}):</span>
        <span class="status-pill status-ok" data-buzzer-pill>Ready</span>
      </div>
      <div class="buzzer-btn-row">
        <button type="button" class="btn btn-sm btn-subtle" data-buzzer-action="buzzer_test">Test Beep</button>
        <button type="button" class="btn btn-sm btn-subtle" data-buzzer-action="buzzer_mute">Mute</button>
        <button type="button" class="btn btn-sm btn-subtle" data-buzzer-action="buzzer_unmute">Unmute</button>
      </div>
    `;
    host.appendChild(strip);

    strip.querySelectorAll('[data-buzzer-action]').forEach((btn) => {
      btn.addEventListener('click', async () => {
        const cmd = btn.getAttribute('data-buzzer-action');
        const hw = typeof getHardwareFn === 'function' ? getHardwareFn() : null;
        if (!hw || !hw.client || hw.client.state !== 'CONNECTED') {
          if (window.CommonUI && CommonUI.toast) CommonUI.toast('Connect to ESP hardware first to trigger buzzer', 'warning');
          return;
        }
        try {
          await hw.client.sendCommand({ command: cmd, projectNumber });
          const pill = strip.querySelector('[data-buzzer-pill]');
          if (pill) {
            if (cmd === 'buzzer_mute') { pill.className = 'status-pill status-warn'; pill.textContent = 'Muted'; }
            else if (cmd === 'buzzer_unmute') { pill.className = 'status-pill status-ok'; pill.textContent = 'Armed'; }
            else { pill.className = 'status-pill status-info'; pill.textContent = 'Beeped'; }
          }
        } catch (e) {
          if (window.CommonUI && CommonUI.toast) CommonUI.toast('Buzzer command failed: ' + e.message, 'error');
        }
      });
    });
  }

  window.HardwareBuzzerUI = { attach: attachBuzzerWidget };
})();
