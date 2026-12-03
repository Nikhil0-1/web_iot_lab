/**
 * Project 12: Digital Notice Board - High-Fidelity OLED Simulation Engine
 * 1:1 Pixel-accurate emulation of SSD1306 128x64 I2C monochrome OLED display.
 */

const NoticeBoard12Sim = {
  canvas: null,
  ctx: null,
  message: 'TECH IOT WARRIORS: PROJECT 12 NOTICE BOARD!',
  fontSize: 2,         // 1: 6x8 px, 2: 12x16 px, 3: 18x24 px
  scrollSpeed: 2,      // 0 = static, 1 = slow, 2 = normal, 4 = fast
  align: 'center',     // 'left' | 'center' | 'right'
  scrollX: 128,
  textWidth: 0,
  isLongMessage: false,
  networkMode: 'SIM',
  deviceIp: 'VIRTUAL',
  animId: null,
  lastFrameTime: 0,

  init() {
    this.canvas = document.getElementById('oled-canvas');
    if (!this.canvas) return;
    this.ctx = this.canvas.getContext('2d');
    this.recalculateMetrics();
    this.startLoop();
  },

  recalculateMetrics() {
    const charWidth = this.fontSize * 6;
    this.textWidth = this.message.length * charWidth;
    this.isLongMessage = this.textWidth > 120;

    if (!this.isLongMessage || this.scrollSpeed === 0) {
      if (this.align === 'left') {
        this.scrollX = 2;
      } else if (this.align === 'right') {
        this.scrollX = Math.max(2, 126 - this.textWidth);
      } else {
        this.scrollX = Math.max(2, Math.floor((128 - this.textWidth) / 2));
      }
    } else {
      this.scrollX = 128;
    }
  },

  setMessage(msg) {
    if (typeof msg !== 'string') return;
    const sanitized = msg.trim().slice(0, 160);
    this.message = sanitized || 'NOTICE BOARD READY';
    this.recalculateMetrics();
  },

  setDeviceStatus(mode, ip) {
    if (mode) this.networkMode = mode;
    if (ip) this.deviceIp = ip;
  },

  startLoop() {
    if (this.animId) cancelAnimationFrame(this.animId);
    const loop = (timestamp) => {
      if (!this.lastFrameTime) this.lastFrameTime = timestamp;
      const elapsed = timestamp - this.lastFrameTime;
      const frameInterval = (this.scrollSpeed === 4) ? 25 : ((this.scrollSpeed === 1) ? 60 : 35);

      if (elapsed >= frameInterval) {
        this.lastFrameTime = timestamp;
        this.update();
        this.render();
      }
      this.animId = requestAnimationFrame(loop);
    };
    this.animId = requestAnimationFrame(loop);
  },

  stopLoop() {
    if (this.animId) {
      cancelAnimationFrame(this.animId);
      this.animId = null;
    }
  },

  update() {
    if (this.isLongMessage && this.scrollSpeed > 0) {
      this.scrollX -= this.scrollSpeed;
      const minX = -(this.textWidth + 8);
      if (this.scrollX < minX) {
        this.scrollX = 128;
      }
    }
  },

  render() {
    if (!this.ctx || !this.canvas) return;
    const ctx = this.ctx;

    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.fillStyle = '#020617';
    ctx.fillRect(0, 0, this.canvas.width, this.canvas.height);

    ctx.save();
    ctx.scale(2, 2);

    // 1. HEADER REGION (Y: 0..11)
    ctx.fillStyle = '#a78bfa';
    ctx.font = '7px monospace';
    ctx.textBaseline = 'top';
    ctx.textAlign = 'left';
    ctx.fillText('TechIoTWarriors', 2, 1);
    ctx.textAlign = 'right';
    ctx.fillText('P12', 126, 1);

    ctx.strokeStyle = '#7c3aed';
    ctx.lineWidth = 1;
    ctx.beginPath();
    ctx.moveTo(0, 11);
    ctx.lineTo(127, 11);
    ctx.stroke();

    // 2. MESSAGE VIEWPORT (Y: 13..50)
    ctx.save();
    ctx.beginPath();
    ctx.rect(0, 12, 128, 39);
    ctx.clip();

    ctx.fillStyle = '#38bdf8';
    const fontPx = this.fontSize === 1 ? 8 : (this.fontSize === 3 ? 21 : 14);
    ctx.font = `bold ${fontPx}px monospace`;
    ctx.textBaseline = 'top';
    ctx.textAlign = 'left';

    const msgY = this.fontSize === 1 ? 28 : (this.fontSize === 3 ? 20 : 24);
    ctx.fillText(this.message, this.scrollX, msgY);
    ctx.restore();

    // 3. FOOTER REGION (Y: 52..63)
    ctx.strokeStyle = '#7c3aed';
    ctx.beginPath();
    ctx.moveTo(0, 52);
    ctx.lineTo(127, 52);
    ctx.stroke();

    ctx.fillStyle = '#94a3b8';
    ctx.font = '7px monospace';
    ctx.textBaseline = 'top';
    ctx.textAlign = 'left';
    ctx.fillText(`${this.networkMode} ${this.deviceIp}`, 2, 55);

    ctx.textAlign = 'right';
    const speedLabel = (this.scrollSpeed === 0) ? 'STATIC' : `SPD:${this.scrollSpeed}`;
    ctx.fillText(`${speedLabel}`, 126, 55);

    ctx.restore();

    // OLED Phosphor scanline overlay
    ctx.fillStyle = 'rgba(0, 0, 0, 0.18)';
    for (let y = 0; y < this.canvas.height; y += 2) {
      ctx.fillRect(0, y, this.canvas.width, 1);
    }
  }
};

if (typeof window !== 'undefined') {
  window.NoticeBoard12Sim = NoticeBoard12Sim;
}
if (typeof module !== 'undefined' && module.exports) {
  module.exports = NoticeBoard12Sim;
}
