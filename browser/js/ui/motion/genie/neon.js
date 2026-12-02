// Neon's frame of a Sliding flight (genie/flight.js): laser beams shot out of the opener at the window's rim,
// a neon frame traced round it from the side facing the opener, the picture lit behind a lightning seam
// running the same way. `p` is the genie's progress (0 = the window at rest, 1 = in its opener), so a
// close plays the open backwards. All in the accent; the core of every line burns white.
import { NEON_THIN, clamp01, flare, glowStroke, hash, lerp, rgba, smooth, tubeStroke } from './neonLight.js';
import { arcPoint, arcTo, litRect, neonRim, rimOf, seamLine, spanTo } from './neonRim.js';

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
const luma = ([r, g, b]) => (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255;
const mixTo = (rgb, to, t) => rgb.map((v, i) => Math.round(v + (to[i] - v) * t));
// Neighbours for a hueless accent (white, black, a grey), which a hue turn leaves as it is: ice blue and lilac.
const ICE = [96, 190, 250], LILAC = [196, 140, 252];
// The tube a light reads in over its face, as the dust's tints are (theme.css --dust-accent-alt): a dark accent is
// lifted toward white on the dark face, a pale one deepened toward black on the light face. Pure.
export const neonColors = (rgb, dark) => {
  const l = luma(rgb);
  const base = dark && l < 0.32 ? mixTo(rgb, [255, 255, 255], 0.62) : !dark && l > 0.72 ? mixTo(rgb, [0, 0, 0], 0.48) : rgb;
  const hueless = Math.max(...rgb) - Math.min(...rgb) < 28;
  return hueless ? [base, mixTo(base, ICE, 0.6), base, mixTo(base, LILAC, 0.6)] : [base, hueTurn(base, 36), base, hueTurn(base, -36)];
};
// The accent a child of <body> would wear: read off its #rrggbb where it is one, without touching the page; any
// other notation is asked of a probe, which costs a style pass on each side of it.
const accentRgb = (doc) => {
  const hex = /^#([0-9a-f]{6})$/i.exec(globalThis.getComputedStyle?.(doc.body)?.getPropertyValue('--accent').trim() ?? '');
  if (hex) return [0, 2, 4].map((i) => parseInt(hex[1].slice(i, i + 2), 16));
  const probe = doc.createElement('span');
  probe.style.color = 'var(--accent)';
  doc.body.appendChild(probe);
  const m = String(globalThis.getComputedStyle?.(probe).color ?? '').match(/\d+(\.\d+)?/g);
  probe.remove();
  return m?.length >= 3 ? m.slice(0, 3).map(Number) : FALLBACK_RGB;
};
export function neonLook(doc = globalThis.document, radius = 10) {
  let rgb = FALLBACK_RGB, dark = true;
  try {
    dark = doc.documentElement?.getAttribute?.('data-theme') !== 'light';
    rgb = accentRgb(doc);
  } catch { /* no layout to ask: the brand violet */ }
  return { radius, colors: neonColors(rgb, dark) };
}

// A beam from (sx, sy) to (hx, hy) in `color`, transparent at its tail; `layers` are [width, alpha] pairs, each
// width times `width`. One path, stroked per layer.
function beam(ctx, sx, sy, hx, hy, color, tailA, headA, layers, width = 1) {
  const g = ctx.createLinearGradient(sx, sy, hx, hy);
  g.addColorStop(0, rgba(color, tailA));
  g.addColorStop(1, rgba(color, headA));
  ctx.strokeStyle = g;
  ctx.beginPath(); ctx.moveTo(sx, sy); ctx.lineTo(hx, hy);
  for (let i = 0; i < layers.length; i++) {
    ctx.lineWidth = layers[i][0] * width * NEON_THIN; ctx.globalAlpha = layers[i][1]; ctx.stroke();
  }
  ctx.globalAlpha = 1;
}
const BEAM = [[6, 0.18], [2.2, 0.55], [1, 1]];
const TRACER_LEAD = [[7, 0.25], [2.2, 1]], TRACER = [[4, 0.25], [1, 1]];

// `targets` is [x0, y0, x1, y1, …] (neonRim.js rimOf), (ox, oy) the opener's centre.
function paintBeams(ctx, targets, ox, oy, look, reveal) {
  const fade = 1 - smooth((reveal - NEON_BEAMS.fade) / 0.3);
  if (fade <= 0) return;
  for (let i = 0; i < BEAMS; i++) {
    const h = smooth((reveal - NEON_BEAMS.from - i * NEON_BEAMS.stagger) / NEON_BEAMS.span);
    if (h <= 0) continue;
    const tx = targets[2 * i], ty = targets[2 * i + 1];
    const hx = lerp(ox, tx, h), hy = lerp(oy, ty, h), tail = Math.max(0, h - 0.6);
    const color = look.colors[i % look.colors.length];
    const thick = i % 3 === 0 ? 2.2 : 1;
    beam(ctx, lerp(ox, tx, tail), lerp(oy, ty, tail), hx, hy, color, 0, fade, BEAM, thick);
    if (h >= 1) { flare(ctx, tx, ty, color, 5 + 3 * thick, fade * 0.8); continue; }
    flare(ctx, hx, hy, color, 6 + 6 * thick, fade);
    const len = Math.hypot(tx - ox, ty - oy) || 1, ux = (tx - ox) / len, uy = (ty - oy) / len;
    for (let s = 0; s < SPARKS; s++) {
      const k = hash(i * 7 + s, Math.floor(h * 24)), back = 6 + 22 * k, off = (hash(s, i + k) - 0.5) * 9;
      flare(ctx, hx - ux * back - uy * off, hy - uy * back + ux * off, color, 2.2, fade * (1 - k));
    }
  }
}

// The lasers drawing the frame: a fan out of the opener onto each tip ([x0, y0, x1, y1]) as it runs round the rim.
function paintTracers(ctx, ox, oy, tips, look, alpha) {
  for (let j = 0; j < tips.length; j += 2) {
    const tx = tips[j], ty = tips[j + 1];
    const len = Math.hypot(tx - ox, ty - oy) || 1;
    const nx = -(ty - oy) / len, ny = (tx - ox) / len;
    for (let k = 0; k < TRACERS; k++) {
      const off = (k - (TRACERS - 1) / 2) * TRACER_FAN_PX, color = look.colors[k % look.colors.length];
      beam(ctx, ox + nx * off, oy + ny * off, tx, ty, color, 0.15 * alpha, alpha, k === 0 ? TRACER_LEAD : TRACER);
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
  const zx = side === 'left' || side === 'right' ? 1 : 0, zy = 1 - zx;   // the axis the lightning zigzags along
  const n = Math.max(6, Math.round(Math.hypot(bx - ax, by - ay) / 18));
  ctx.globalCompositeOperation = 'lighter';
  ctx.beginPath(); ctx.moveTo(ax, ay); ctx.lineTo(bx, by);
  glowStroke(ctx, look.colors[0], dim, 2.4);   // the laser line, lightning over it
  ctx.beginPath();
  for (let i = 0; i <= n; i++) {
    const u = i / n, off = i === 0 || i === n ? 0 : (hash(i, step) - 0.5) * 2 * ZAG_PX;
    const x = lerp(ax, bx, u) + zx * off, y = lerp(ay, by, u) + zy * off;
    if (i) ctx.lineTo(x, y); else ctx.moveTo(x, y);
  }
  glowStroke(ctx, look.colors[0], 0.6 * dim, 1.2);
  ctx.globalCompositeOperation = 'source-over';
}

// One frame: the beams and the frame are light ('lighter'), the picture is paint.
const TIPS = new Float64Array(4);   // the two tracing tips of the frame in flight, [x0, y0, x1, y1]
export function paintNeon(ctx, shot, win, icon, side, p, look) {
  const reveal = 1 - p;
  const { arc, targets } = rimOf(win, side, look.radius, BEAMS), total = arc.total;
  const ox = icon.left + icon.width / 2, oy = icon.top + icon.height / 2;
  paintPicture(ctx, shot, win, side, look, reveal);
  ctx.save();
  ctx.lineCap = 'round'; ctx.lineJoin = 'round';
  ctx.globalCompositeOperation = 'lighter';
  paintBeams(ctx, targets, ox, oy, look, reveal);
  const f = smooth((reveal - NEON_FRAME.from) / NEON_FRAME.span);
  const fade = 1 - smooth((reveal - NEON_FRAME.fade) / (1 - NEON_FRAME.fade));
  if (f > 0 && fade > 0) {
    const half = (f * total) / 2;
    const trace = () => { spanTo(ctx, arc, 0, half); spanTo(ctx, arc, total - half, total); };
    tubeStroke(ctx, trace, () => arcTo(ctx, arc), look.colors[0], fade, f);
    if (f < 1) {
      arcPoint(arc, half, TIPS, 0); arcPoint(arc, total - half, TIPS, 2);
      paintTracers(ctx, ox, oy, TIPS, look, 1 - smooth((f - 0.85) / 0.15));
    }
  }
  ctx.restore();
}
