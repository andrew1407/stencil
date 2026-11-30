// How Neon's light is drawn (genie/neon.js, control/checkNeon.js): the shared curves and noise, a line laid down as
// stacked strokes, the frame's tube, and flares stamped from a sprite per colour. In CSS px on a context that carries
// the device scale. Desktop twin: support/genie/neonLight.hpp.

// Every line's width is scaled by this: the tubes and beams read finer (user report).
export const NEON_THIN = 1 / 1.3;
const WHITE = [255, 255, 255];
// Flare sprites (px) and how many colours are kept before the cache starts over: a handful per accent.
const SPRITE_PX = 64;
const SPRITE_CAP = 32;

export const clamp01 = (v) => Math.min(1, Math.max(0, v));
export const smooth = (v) => { const x = clamp01(v); return x * x * (3 - 2 * x); };
export const lerp = (a, b, t) => a + (b - a) * t;
// A stable 0–1 noise per integer pair: the flicker and the zigzag change by step, not by frame rate.
export const hash = (a, b = 0) => { const s = Math.sin(a * 127.1 + b * 311.7) * 43758.5453; return s - Math.floor(s); };
export const rgba = ([r, g, b], a) => `rgba(${r},${g},${b},${clamp01(a).toFixed(3)})`;

export const polyline = (ctx, pts) => () => {
  ctx.moveTo(pts[0][0], pts[0][1]);
  for (let i = 1; i < pts.length; i++) ctx.lineTo(pts[i][0], pts[i][1]);
};

// `trace` stroked once per [width, alpha, colour?] layer; a layer without a colour takes `color`.
export function strokeLayers(ctx, trace, color, alpha, layers) {
  for (const [w, a, c] of layers) {
    ctx.beginPath();
    trace();
    ctx.lineWidth = w * NEON_THIN;
    ctx.strokeStyle = rgba(c ?? color, a * alpha);
    ctx.stroke();
  }
}

// A line drawn as light: wide and faint, then narrower and brighter, a white core last.
export const glowStroke = (ctx, trace, color, alpha, width) => strokeLayers(ctx, trace, color, alpha, [
  [width * 9, 0.06], [width * 5, 0.14], [width * 2.4, 0.35], [width, 0.9], [width * 0.45, 1, WHITE]]);

// The frame as a neon tube: a faint tint and a halo inside it, a bloom brighter toward the line, a white-hot core.
export function tubeStroke(ctx, trace, rimPath, color, alpha, lit) {
  ctx.save();
  ctx.beginPath();
  rimPath();
  ctx.fillStyle = rgba(color, 0.07 * alpha * lit);
  ctx.fill();
  ctx.clip();
  strokeLayers(ctx, trace, color, alpha, [[30, 0.1], [14, 0.2], [6, 0.3]]);
  ctx.restore();
  strokeLayers(ctx, trace, color, alpha, [[22, 0.08], [11, 0.17], [5, 0.38], [2.6, 0.9], [1.3, 0.95, WHITE]]);
}

const sprites = new Map();
const spriteOf = (color) => {
  const key = color.join(',');
  if (sprites.has(key)) return sprites.get(key);
  if (sprites.size >= SPRITE_CAP) sprites.clear();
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
