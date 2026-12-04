// Neon's voice visual: short tubes of light thrown off the mic's tile while it listens, more of them and longer
// the louder the voice (level squared, as the motes, so room hum stays dark), each an accent glow round a
// white-hot core that flies out, slows and fades. Pure parts node-testable; voiceDust.js runs the canvas.
import { edgePoint, rollCount } from './voiceEmit.js';

export const SPLASH_SILENCE = 0.06;          // below this level nothing is thrown
const SPLASH_RATE = 9;                       // splashes per 60 Hz frame at full level
export const SPLASH_MAX = 140;               // alive at once
const SPLASH_LIFE_MS = Object.freeze([240, 560]);
const SPLASH_BLUR = 9;                       // the glow's shadow blur, px

export const splashCount = (level, dt, rnd) => rollCount(SPLASH_RATE, SPLASH_SILENCE, level, dt, rnd);

export const newSplash = (w, h, level, rnd = Math.random) => {
  const a = rnd() * 2 * Math.PI;
  const { x, y } = edgePoint(w, h, a);
  return {
    x, y, a, age: 0,
    speed: (70 + 170 * level) * (0.7 + 0.6 * rnd()),        // px/s
    len: (4 + 18 * level) * (0.6 + 0.8 * rnd()),            // the tube's length, px
    width: 1.2 + 1.6 * level,
    life: SPLASH_LIFE_MS[0] + rnd() * (SPLASH_LIFE_MS[1] - SPLASH_LIFE_MS[0]),
  };
};

export const stepSplash = (s, dt) => {
  const k = dt / 1000;
  s.x += Math.cos(s.a) * s.speed * k;
  s.y += Math.sin(s.a) * s.speed * k;
  s.speed *= Math.exp(-dt / 280);
  s.age += dt;
  return s.age < s.life;
};

// Full for the first 15% of a life, then fading out.
export const splashAlpha = (s) => {
  const p = s.age / s.life;
  return p < 0.15 ? 1 : Math.max(0, 1 - (p - 0.15) / 0.85);
};

// The glow strokes on one layer blurred once a frame (never once per stroke), then the white cores over it, centred on (cx, cy).
const layers = new WeakMap();   // the target canvas -> its glow layer
const layerFor = (canvas) => {
  let layer = layers.get(canvas);
  if (!layer) layers.set(canvas, layer = document.createElement('canvas'));
  if (layer.width !== canvas.width || layer.height !== canvas.height) Object.assign(layer, { width: canvas.width, height: canvas.height });
  return layer;
};

const strokeAll = (ctx, splashes, cx, cy, core) => {
  for (const s of splashes) {
    ctx.globalAlpha = splashAlpha(s) * (core ? 0.9 : 0.75);
    ctx.lineWidth = core ? s.width * 0.45 : s.width + 1.4;
    ctx.beginPath();
    ctx.moveTo(cx + s.x - Math.cos(s.a) * s.len, cy + s.y - Math.sin(s.a) * s.len);
    ctx.lineTo(cx + s.x, cy + s.y);
    ctx.stroke();
  }
};

export const drawSplashes = (ctx, splashes, cx, cy, glow, core = '#ffffff') => {
  const layer = layerFor(ctx.canvas), lc = layer.getContext('2d');
  lc.setTransform(1, 0, 0, 1, 0, 0);
  lc.clearRect(0, 0, layer.width, layer.height);
  lc.setTransform(ctx.getTransform());
  Object.assign(lc, { lineCap: 'round', strokeStyle: glow });
  strokeAll(lc, splashes, cx, cy, null);
  ctx.save();
  ctx.setTransform(1, 0, 0, 1, 0, 0);
  Object.assign(ctx, { globalAlpha: 1, shadowBlur: SPLASH_BLUR, shadowColor: glow });   // device px: no transform scales a shadow
  ctx.drawImage(layer, 0, 0);
  ctx.restore();
  Object.assign(ctx, { lineCap: 'round', strokeStyle: core });
  strokeAll(ctx, splashes, cx, cy, core);
  ctx.globalAlpha = 1;
};
