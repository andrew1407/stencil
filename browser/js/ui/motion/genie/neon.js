// Neon's frame of a Sliding flight (genie/flight.js): laser beams shot out of the opener at the window's rim,
// a neon frame traced round it from the side facing the opener, the picture lit behind a lightning seam
// running the same way. `p` is the genie's progress (0 = the window at rest, 1 = in its opener), so a
// close plays the open backwards. All in the accent; the core of every line burns white.
import { NEON_THIN, clamp01, flare, glowStroke, hash, lerp, polyline, rgba, smooth, tubeStroke } from './neonLight.js';
import { litRect, neonRim, rimOf, rimSpan, seamLine } from './neonRim.js';

export { NEON_THIN, neonRim };
// Phases over the reveal (1 - p): beams fly, the frame traces, the picture lights.
export const NEON_BEAMS = Object.freeze({ from: 0, span: 0.34, stagger: 0.007, fade: 0.62 });
export const NEON_FRAME = Object.freeze({ from: 0.22, span: 0.4, fade: 0.86 });
export const NEON_LIGHT = Object.freeze({ from: 0.42, span: 0.5 });
// Glow reach (CSS px) past the window: the flight's canvas is padded by this much.
export const NEON_PAD_PX = 36;
const BEAMS = 26;
// Lasers per tracing tip, fanned this many px apart where they leave the opener.
const TRACERS = 4;
const TRACER_FAN_PX = 5;
const SPARKS = 3;
const ZAG_PX = 7;
const FLICKER_STEPS = 48;

// The accent as RGB, with a cooler and a warmer neighbour (±36° of hue) the thin beams alternate with.
const FALLBACK_RGB = [124, 58, 237];
const hueTurn = ([r, g, b], deg) => {
  const c = Math.cos((deg * Math.PI) / 180), s = Math.sin((deg * Math.PI) / 180), k = (1 - c) / 3, q = Math.sqrt(1 / 3) * s;
  const m = [c + k, k - q, k + q];
  const ch = (v) => Math.round(clamp01(v / 255) * 255);
  return [ch(r * m[0] + g * m[1] + b * m[2]), ch(r * m[2] + g * m[0] + b * m[1]), ch(r * m[1] + g * m[2] + b * m[0])];
};
export function neonLook(doc = globalThis.document, radius = 10) {
  let rgb = FALLBACK_RGB;
  try {
    const probe = doc.createElement('span');
    probe.style.color = 'var(--accent)';
    doc.body.appendChild(probe);
    const m = String(globalThis.getComputedStyle?.(probe).color ?? '').match(/\d+(\.\d+)?/g);
    probe.remove();
    if (m?.length >= 3) rgb = m.slice(0, 3).map(Number);
  } catch { /* no layout to ask: the brand violet */ }
  return { radius, colors: [rgb, hueTurn(rgb, 36), rgb, hueTurn(rgb, -36)] };
}

// A beam from (sx, sy) to (hx, hy) in `color`, transparent at its tail; `layers` are [width, alpha] pairs.
function beam(ctx, sx, sy, hx, hy, color, tailA, headA, layers) {
  const g = ctx.createLinearGradient(sx, sy, hx, hy);
  g.addColorStop(0, rgba(color, tailA));
  g.addColorStop(1, rgba(color, headA));
  ctx.strokeStyle = g;
  for (const [w, a] of layers) {
    ctx.beginPath(); ctx.moveTo(sx, sy); ctx.lineTo(hx, hy);
    ctx.lineWidth = w * NEON_THIN; ctx.globalAlpha = a; ctx.stroke();
  }
  ctx.globalAlpha = 1;
}

function paintBeams(ctx, targets, origin, look, reveal) {
  const fade = 1 - smooth((reveal - NEON_BEAMS.fade) / 0.3);
  if (fade <= 0) return;
  const [ox, oy] = origin;
  for (let i = 0; i < BEAMS; i++) {
    const h = smooth((reveal - NEON_BEAMS.from - i * NEON_BEAMS.stagger) / NEON_BEAMS.span);
    if (h <= 0) continue;
    const [tx, ty] = targets[i];
    const hx = lerp(ox, tx, h), hy = lerp(oy, ty, h), tail = Math.max(0, h - 0.6);
    const color = look.colors[i % look.colors.length];
    const thick = i % 3 === 0 ? 2.2 : 1;
    beam(ctx, lerp(ox, tx, tail), lerp(oy, ty, tail), hx, hy, color, 0, fade, [[thick * 6, 0.18], [thick * 2.2, 0.55], [thick, 1]]);
    if (h >= 1) { flare(ctx, tx, ty, color, 5 + 3 * thick, fade * 0.8); continue; }
    flare(ctx, hx, hy, color, 6 + 6 * thick, fade);
    const len = Math.hypot(tx - ox, ty - oy) || 1, ux = (tx - ox) / len, uy = (ty - oy) / len;
    for (let s = 0; s < SPARKS; s++) {
      const k = hash(i * 7 + s, Math.floor(h * 24)), back = 6 + 22 * k, off = (hash(s, i + k) - 0.5) * 9;
      flare(ctx, hx - ux * back - uy * off, hy - uy * back + ux * off, color, 2.2, fade * (1 - k));
    }
  }
}

// The lasers drawing the frame: a fan out of the opener onto each tip as it runs round the rim.
function paintTracers(ctx, origin, tips, look, alpha) {
  for (const [tx, ty] of tips) {
    const len = Math.hypot(tx - origin[0], ty - origin[1]) || 1;
    const nx = -(ty - origin[1]) / len, ny = (tx - origin[0]) / len;
    for (let k = 0; k < TRACERS; k++) {
      const off = (k - (TRACERS - 1) / 2) * TRACER_FAN_PX, color = look.colors[k % look.colors.length];
      beam(ctx, origin[0] + nx * off, origin[1] + ny * off, tx, ty, color, 0.15 * alpha, alpha,
           [[k === 0 ? 7 : 4, 0.25], [k === 0 ? 2.2 : 1, 1]]);
    }
    flare(ctx, tx, ty, look.colors[0], 16, alpha);
    flare(ctx, tx, ty, look.colors[1], 7, alpha);
  }
}

// How much of the window is lit at `reveal`, 0–1: the seam's place and a theme swap's clip (genie/neonSwap.js).
export const neonLit = (reveal) => smooth((reveal - NEON_LIGHT.from) / NEON_LIGHT.span);
function paintPicture(ctx, shot, win, side, look, reveal) {
  const w = neonLit(reveal);
  if (w <= 0) return;
  const step = Math.floor(reveal * FLICKER_STEPS);
  const dim = w < 1 && hash(step, 3) < 0.18 ? 0.45 : 1;
  const [x, y, cw, ch] = litRect(win, side, w);
  if (shot) {   // none in a theme swap: the new page itself lights behind the seam (genie/neonSwap.js)
    ctx.save();
    ctx.beginPath(); ctx.rect(x, y, cw, ch); ctx.clip();
    ctx.drawImage(shot, win.left, win.top, win.width, win.height);
    ctx.restore();
  }
  if (w >= 1) return;
  const [[ax, ay], [bx, by]] = seamLine(win, side, w);
  const along = side === 'left' || side === 'right' ? [0, 1] : [1, 0];
  const n = Math.max(6, Math.round(Math.hypot(bx - ax, by - ay) / 18));
  const zig = Array.from({ length: n + 1 }, (_, i) => {
    const u = i / n, off = i === 0 || i === n ? 0 : (hash(i, step) - 0.5) * 2 * ZAG_PX;
    return [lerp(ax, bx, u) + along[1] * off, lerp(ay, by, u) + along[0] * off];
  });
  ctx.globalCompositeOperation = 'lighter';
  glowStroke(ctx, polyline(ctx, [[ax, ay], [bx, by]]), look.colors[0], dim, 2.4);   // the laser line, lightning over it
  glowStroke(ctx, polyline(ctx, zig), look.colors[0], 0.6 * dim, 1.2);
  ctx.globalCompositeOperation = 'source-over';
}

// One frame: the beams and the frame are light ('lighter'), the picture is paint.
export function paintNeon(ctx, shot, win, icon, side, p, look) {
  const reveal = 1 - p;
  const { rim, lens, total, targets } = rimOf(win, side, look.radius, BEAMS);
  const origin = [icon.left + icon.width / 2, icon.top + icon.height / 2];
  paintPicture(ctx, shot, win, side, look, reveal);
  ctx.save();
  ctx.lineCap = 'round'; ctx.lineJoin = 'round';
  ctx.globalCompositeOperation = 'lighter';
  paintBeams(ctx, targets, origin, look, reveal);
  const f = smooth((reveal - NEON_FRAME.from) / NEON_FRAME.span);
  const fade = 1 - smooth((reveal - NEON_FRAME.fade) / (1 - NEON_FRAME.fade));
  if (f > 0 && fade > 0) {
    const half = (f * total) / 2;
    const a = rimSpan(rim, lens, 0, half), b = rimSpan(rim, lens, total - half, total);
    const trace = () => { polyline(ctx, a)(); polyline(ctx, b)(); };
    tubeStroke(ctx, trace, polyline(ctx, rim), look.colors[0], fade, f);
    if (f < 1) paintTracers(ctx, origin, [a.at(-1), b[0]], look, 1 - smooth((f - 0.85) / 0.15));
  }
  ctx.restore();
}
