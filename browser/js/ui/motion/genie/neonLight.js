// How Neon's light is drawn (genie/neon.js, control/checkNeon.js, control/revealNeon.js): the shared curves and
// noise, a path laid down as stacked strokes, the frame's tube, flares stamped from a sprite per colour, and the
// canvas a small light plays on. In CSS px on a context that carries the device scale. Desktop twin: support/genie/neonLight.hpp.

import { hash } from './noise.js';

export { hash };

// Every line's width is scaled by this: the tubes and beams read finer (user report).
export const NEON_THIN = 1 / 1.3;
const WHITE = [255, 255, 255];
// Flare sprites (px) and how many colours are kept before the cache starts over: a handful per accent.
const SPRITE_PX = 64;
const SPRITE_CAP = 32;

// The level a control's light plays at: over the page, under the windows (modalShell.css).
export const NEON_LIGHT_Z = 100012;

export const clamp01 = (v) => Math.min(1, Math.max(0, v));
export const smooth = (v) => { const x = clamp01(v); return x * x * (3 - 2 * x); };
export const lerp = (a, b, t) => a + (b - a) * t;
// 1, or `low` on the steps (`rate` per play) whose noise falls under `odds`: a tube's flicker.
export const stutter = (t, rate, odds, low) => (hash(Math.floor(t * rate)) < odds ? low : 1);
export const rgba = ([r, g, b], a) => `rgba(${r},${g},${b},${clamp01(a).toFixed(3)})`;

// Any CSS colour (a skin's may be oklch) as [r, g, b]: painted once onto a pixel, or read off rgb() without a canvas.
let probe;
export const rgbOf = (css) => {
  try {
    probe ??= globalThis.document?.createElement?.('canvas')?.getContext?.('2d', { willReadFrequently: true }) ?? null;
    if (probe) {
      probe.clearRect(0, 0, 1, 1);
      probe.fillStyle = '#000'; probe.fillStyle = css;
      probe.fillRect(0, 0, 1, 1);
      return [...probe.getImageData(0, 0, 1, 1).data.slice(0, 3)];
    }
  } catch { /* no pixels to read: the numbers below */ }
  return (String(css).match(/rgba?\(([^)]*)\)/)?.[1].match(/[\d.]+/g) ?? ['255', '255', '255']).slice(0, 3).map(Number);
};

// The context's current path stroked once per [width, alpha, colour?] layer, each width times `width`; a layer
// without a colour takes `color`. The path is laid once however many layers stroke it.
export function strokeLayers(ctx, color, alpha, layers, width = 1) {
  for (let i = 0; i < layers.length; i++) {
    const layer = layers[i];
    ctx.lineWidth = layer[0] * width * NEON_THIN;
    ctx.strokeStyle = rgba(layer[2] ?? color, layer[1] * alpha);
    ctx.stroke();
  }
}

// A line drawn as light: wide and faint, then narrower and brighter, a white core last.
const GLOW = [[9, 0.06], [5, 0.14], [2.4, 0.35], [1, 0.9], [0.45, 1, WHITE]];
export const glowStroke = (ctx, color, alpha, width) => strokeLayers(ctx, color, alpha, GLOW, width);

// The frame as a neon tube: a faint tint and a halo inside it, a bloom brighter toward the line, a white-hot core.
const TUBE_HALO = [[30, 0.1], [14, 0.2], [6, 0.3]];
const TUBE = [[22, 0.08], [11, 0.17], [5, 0.38], [2.6, 0.9], [1.3, 0.95, WHITE]];
export function tubeStroke(ctx, trace, rimPath, color, alpha, lit) {
  ctx.save();
  ctx.beginPath();
  rimPath();
  ctx.fillStyle = rgba(color, 0.07 * alpha * lit);
  ctx.fill();
  ctx.clip();
  ctx.beginPath();
  trace();
  strokeLayers(ctx, color, alpha, TUBE_HALO);
  ctx.restore();   // the clip goes; the path is no part of the saved state, so it stays for the bloom
  strokeLayers(ctx, color, alpha, TUBE);
}

const sprites = new Map();
let spriteBy = new WeakMap();   // a look's colour array → its sprite, found without building its key
const spriteOf = (color) => {
  let sprite = spriteBy.get(color);
  if (sprite === undefined) spriteBy.set(color, sprite = spriteFor(color));
  return sprite;
};
const spriteFor = (color) => {
  const key = color.join(',');
  if (sprites.has(key)) return sprites.get(key);
  if (sprites.size >= SPRITE_CAP) { sprites.clear(); spriteBy = new WeakMap(); }
  let sprite = null;
  try {
    const c = globalThis.document?.createElement?.('canvas');
    const g = c?.getContext?.('2d');
    if (g) {
      c.width = c.height = SPRITE_PX;
      const r = SPRITE_PX / 2, grad = g.createRadialGradient(r, r, 0, r, r, r);
      grad.addColorStop(0, rgba(WHITE, 1)); grad.addColorStop(0.25, rgba(color, 0.8)); grad.addColorStop(1, rgba(color, 0));
      g.fillStyle = grad;
      g.fillRect(0, 0, SPRITE_PX, SPRITE_PX);
      sprite = c;
    }
  } catch { sprite = null; }
  sprites.set(key, sprite);
  return sprite;
};

// A glow round (x, y): white at the centre into the colour. A radial gradient per flare (a hundred a frame) cost
// more than the rest of the frame, so it is stamped from a sprite where a canvas can be made.
export function flare(ctx, x, y, color, size, alpha) {
  if (alpha <= 0.01) return;
  const sprite = spriteOf(color);
  if (sprite) {
    const was = ctx.globalAlpha;
    ctx.globalAlpha = clamp01(alpha);
    ctx.drawImage(sprite, x - size, y - size, 2 * size, 2 * size);
    ctx.globalAlpha = was;
    return;
  }
  const g = ctx.createRadialGradient(x, y, 0, x, y, size);
  g.addColorStop(0, rgba(WHITE, alpha)); g.addColorStop(0.25, rgba(color, 0.8 * alpha)); g.addColorStop(1, rgba(color, 0));
  ctx.fillStyle = g;
  ctx.beginPath();
  ctx.arc(x, y, size, 0, Math.PI * 2);
  ctx.fill();
}

// A canvas of `w × h` CSS px at the device scale (2× at most), its context scaled to CSS px; null where none can be
// made. The caller places and mounts it.
export function lightCanvas(w, h, className) {
  const stage = globalThis.document?.createElement?.('canvas');
  const ctx = stage?.getContext?.('2d');
  if (!ctx) return null;
  const dpr = Math.min(globalThis.devicePixelRatio || 1, 2);
  stage.className = className;
  stage.width = Math.round(w * dpr);
  stage.height = Math.round(h * dpr);
  stage.style.width = `${w}px`;
  stage.style.height = `${h}px`;
  ctx.scale(dpr, dpr);
  return { stage, ctx };
}

// A light played over the page: a fixed canvas of `w × h` CSS px at (left, top), `paint(ctx, t, stage)` run each frame
// of `ms` (t 0–1) and the canvas removed as it ends or is stopped, when `done` runs. Its stop; null where none can be made.
export function playLight({ left, top, w, h }, className, zIndex, ms, paint, done = null) {
  const made = lightCanvas(w, h, className);
  if (!made) return null;
  const { stage, ctx } = made;
  Object.assign(stage.style, { position: 'fixed', left: `${left}px`, top: `${top}px`, pointerEvents: 'none', zIndex: String(zIndex) });
  globalThis.document.body.appendChild(stage);
  const t0 = globalThis.performance.now();
  let raf = 0, stopped = false;
  const stop = () => {
    if (stopped) return;
    stopped = true;
    globalThis.cancelAnimationFrame(raf);
    stage.remove();
    done?.();
  };
  const frame = (now) => {
    const t = (now - t0) / Math.max(1, ms);
    ctx.clearRect(0, 0, w, h);
    if (t >= 1) { stop(); return; }
    paint(ctx, t, stage);
    raf = globalThis.requestAnimationFrame(frame);
  };
  raf = globalThis.requestAnimationFrame(frame);
  return stop;
}
