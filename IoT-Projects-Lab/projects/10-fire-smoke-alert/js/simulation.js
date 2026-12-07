/**
 * Project 10: Fire & Smoke Alert - Simulation Engine
 * Particle canvas for smoke plume & thermal convective dynamics.
 */

const SmokeSim = {
  canvas: null,
  ctx: null,
  animId: null,
  smokePpm: 65,
  thresholdPpm: 300,
  flameDetected: false,
  isWarmedUp: true,
  audioMuted: false,
  sirenOsc: null,
  sirenGain: null,
  audioCtx: null,
  particles: [],

  init() {
    this.canvas = document.getElementById('smoke-canvas');
    if (!this.canvas) return;
    this.ctx = this.canvas.getContext('2d');
    this.initParticles();
    this.startLoop();
  },

  initParticles() {
    this.particles = [];
    for (let i = 0; i < 45; i++) {
      this.particles.push({
        x: 340 + (Math.random() - 0.5) * 80,
        y: 270 - Math.random() * 260,
        vx: (Math.random() - 0.5) * 1.2,
        vy: -0.8 - Math.random() * 1.5,
        radius: 8 + Math.random() * 22,
        alpha: 0.1 + Math.random() * 0.4
      });
    }
  },

  startLoop() {
    if (this.animId) cancelAnimationFrame(this.animId);
    const loop = () => {
      this.update();
      this.render();
      this.animId = requestAnimationFrame(loop);
    };
    this.animId = requestAnimationFrame(loop);
  },

  update() {
    const ppm = (this.smokePpm === null || isNaN(this.smokePpm)) ? 0 : this.smokePpm;
    const intensity = Math.min(3.5, Math.max(0.4, ppm / 150));

    this.particles.forEach(p => {
      p.y += p.vy * intensity;
      p.x += p.vx * intensity + (Math.random() - 0.5) * 0.5;
      p.radius += 0.15;
      p.alpha -= 0.003 * intensity;

      if (p.y < 0 || p.alpha <= 0) {
        p.x = 340 + (Math.random() - 0.5) * (this.flameDetected ? 60 : 30);
        p.y = 270;
        p.radius = 6 + Math.random() * 10;
        p.alpha = ppm > 150 ? (0.2 + Math.random() * 0.45) : 0.08;
      }
    });

    const isAlarm = (ppm >= this.thresholdPpm) || this.flameDetected;
    if (isAlarm && !this.audioMuted && (typeof currentMode === 'undefined' || currentMode === 'sim' || ppm > 0)) {
      this.playSirenTone();
    } else {
      this.stopSirenTone();
    }
  },

  render() {
    if (!this.ctx || !this.canvas) return;
    const ctx = this.ctx;
    const w = this.canvas.width;
    const h = this.canvas.height;
    const ppm = (this.smokePpm === null || isNaN(this.smokePpm)) ? 0 : this.smokePpm;

    const grad = ctx.createRadialGradient(340, 260, 12, 340, 220, 220);
    grad.addColorStop(0, this.flameDetected ? 'rgba(239,68,68,0.32)' : (ppm > 200 ? 'rgba(245,158,11,0.18)' : 'rgba(56,189,248,0.06)'));
    grad.addColorStop(1, '#050811');
    ctx.fillStyle = grad;
    ctx.fillRect(0, 0, w, h);

    ctx.strokeStyle = 'rgba(255,255,255,0.04)';
    ctx.lineWidth = 1;
    for (let x = 0; x < w; x += 40) {
      ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, h); ctx.stroke();
    }
    for (let y = 0; y < h; y += 40) {
      ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(w, y); ctx.stroke();
    }

    const tNow = Date.now() * 0.006;
    if (this.flameDetected || ppm >= this.thresholdPpm) {
      for (let i = 0; i < 3; i++) {
        const ringP = ((Date.now() * 0.001 + i * 0.33) % 1);
        ctx.strokeStyle = `rgba(239, 68, 68, ${(1 - ringP) * 0.55})`;
        ctx.lineWidth = 2;
        ctx.beginPath();
        ctx.arc(340, 248, 22 + ringP * 110, 0, Math.PI * 2);
        ctx.stroke();
      }
    }

    if (this.flameDetected) {
      // Multi-layered flickering flame cone
      const sway = Math.sin(tNow * 2.2) * 8;
      ctx.fillStyle = 'rgba(239, 68, 68, 0.9)';
      ctx.beginPath();
      ctx.moveTo(312, 268);
      ctx.quadraticCurveTo(322, 200, 340 + sway, 155 + Math.cos(tNow * 3) * 8);
      ctx.quadraticCurveTo(358, 200, 368, 268);
      ctx.closePath();
      ctx.fill();

      ctx.fillStyle = 'rgba(251, 191, 36, 0.95)';
      ctx.beginPath();
      ctx.moveTo(324, 268);
      ctx.quadraticCurveTo(332, 222, 340 - sway * 0.5, 192);
      ctx.quadraticCurveTo(348, 222, 356, 268);
      ctx.closePath();
      ctx.fill();
    } else {
      ctx.fillStyle = ppm > 200 ? '#f59e0b' : '#334155';
      ctx.beginPath();
      ctx.arc(340, 262, 12, 0, Math.PI * 2);
      ctx.fill();
    }

    this.particles.forEach(p => {
      ctx.save();
      const rgb = this.flameDetected ? '239, 68, 68' : (ppm > 200 ? '161, 161, 170' : '113, 113, 122');
      ctx.fillStyle = `rgba(${rgb}, ${Math.max(0, p.alpha)})`;
      ctx.beginPath();
      ctx.arc(p.x, p.y, p.radius, 0, Math.PI * 2);
      ctx.fill();
      ctx.restore();
    });
  },

  playSirenTone() {
    try {
      if (!this.audioCtx) {
        this.audioCtx = new (window.AudioContext || window.webkitAudioContext)();
      }
      if (!this.sirenOsc) {
        this.sirenOsc = this.audioCtx.createOscillator();
        this.sirenGain = this.audioCtx.createGain();
        this.sirenOsc.type = 'sawtooth';
        this.sirenGain.gain.setValueAtTime(0.04, this.audioCtx.currentTime);
        this.sirenOsc.connect(this.sirenGain);
        this.sirenGain.connect(this.audioCtx.destination);
        this.sirenOsc.start();
      }
      const time = this.audioCtx.currentTime;
      const freq = 850 + Math.sin(time * 6) * 350;
      this.sirenOsc.frequency.setValueAtTime(freq, time);
    } catch (e) {}
  },

  stopSirenTone() {
    if (this.sirenOsc) {
      try {
        this.sirenOsc.stop();
        this.sirenOsc.disconnect();
      } catch (e) {}
      this.sirenOsc = null;
    }
  }
};

if (typeof window !== 'undefined') window.SmokeSim = SmokeSim;
if (typeof module !== 'undefined' && module.exports) module.exports = SmokeSim;
