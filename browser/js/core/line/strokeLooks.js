// The stroke's looks beside the plain spark and wake (core/line/strokeFx.js): 'particles' draws the line from its start
// to the point under a tail of motes along all of the drawn line; 'neon' shoots it as a laser, straight and fast, under a head
// that throws sparks, and lands in a flash. In the line's own colour; `at` is the vertex where it flies now.
// Desktop twin: canvas/draw/strokeLooks.hpp.

const TAU = Math.PI * 2;
// A stable 0–1 noise per integer pair: the same mote sits in the same place every frame.
const hash = (a, b = 0) => { const s = Math.sin(a * 127.1 + b * 311.7) * 43758.5453; return s - Math.floor(s); };
// The tail's motes: one per this many px of the segment, within a floor and a ceiling.
const MOTE_EVERY_PX = 3;
const MIN_MOTES = 24;
const MAX_MOTES = 120;
const NEON_SPARKS = 5;
// Neon's lines a little finer than the stroke's own (ui/motion/genie/neon.js NEON_THIN; user report).
const NEON_THIN = 1 / 1.3;

// The neighbours a vertex hangs between (the segments its flight drags), in the drawn points.
const neighbours = (pts, i) => [pts[i - 1], pts[i + 1]].filter(Boolean);

const dot = (ctx, x, y, size) => { ctx.beginPath(); ctx.arc(x, y, size, 0, TAU); ctx.fill(); };

// The line draws itself from its start to the vertex under a tail of motes along all of it: thick and bright at the
// tip, looser and fainter back toward the start; once it lands the tail drifts off the line and fades.
function particlesTail(ctx, k) {
  const { at, from, to, fly, ripple, color, thickness, seed } = k;
  const dx = to.x - from.x, dy = to.y - from.y, len = Math.hypot(dx, dy);
  if (len < 1) return;
  const ux = dx / len, uy = dy / len, drawn = Math.hypot(at.x - from.x, at.y - from.y);
  const n = Math.min(MAX_MOTES, Math.max(MIN_MOTES, Math.round(len / MOTE_EVERY_PX)));
  const size = Math.max(1, thickness * 0.55), gone = fly < 1 ? 0 : ripple;
  ctx.fillStyle = color;
  for (let m = 0; m < n; m++) {
    const h = hash(seed + m, 2), age = (m + hash(m, seed)) / n;   // 0 at the tip, 1 at the start
    const drift = (h - 0.5) * 2 * (2 + 14 * age + 18 * gone) + Math.sin(fly * 9 + m) * 2 * age;
    ctx.globalAlpha = (1 - 0.75 * age) * (1 - gone) ** 1.4;
    dot(ctx, at.x - ux * age * drawn - uy * drift, at.y - uy * age * drawn + ux * drift - (4 * age + 10 * gone) * h,
      size * (1.4 - 0.7 * age));
  }
  if (fly < 1) { ctx.globalAlpha = 1; dot(ctx, at.x, at.y, size * 1.7); }
}

// The tube: wide, faint and coloured, then narrower and brighter, over every dragged segment.
function neonTube(ctx, k, alpha) {
  const { at, pts, i, color, thickness } = k;
  const segs = neighbours(pts, i);
  if (!segs.length || alpha <= 0) return;
  const trace = () => { ctx.beginPath(); for (const p of segs) { ctx.moveTo(p.x, p.y); ctx.lineTo(at.x, at.y); } };
  ctx.lineCap = 'round'; ctx.lineJoin = 'round';
  ctx.strokeStyle = color;
  for (const [w, a] of [[thickness + 18, 0.08], [thickness + 10, 0.16], [thickness + 4, 0.35]]) {
    ctx.globalAlpha = a * alpha; ctx.lineWidth = w * NEON_THIN; trace(); ctx.stroke();
  }
}

function flare(ctx, x, y, color, size, alpha) {
  const g = ctx.createRadialGradient(x, y, 0, x, y, size);
  g.addColorStop(0, 'rgba(255,255,255,1)'); g.addColorStop(0.3, color); g.addColorStop(1, 'rgba(0,0,0,0)');
  ctx.globalAlpha = alpha; ctx.fillStyle = g; dot(ctx, x, y, size);
}

function neonFlying(ctx, k) {
  const { at, pts, i, fly, color, r, thickness, seed } = k;
  const segs = neighbours(pts, i);
  ctx.lineCap = 'round';
  ctx.strokeStyle = '#fff';
  ctx.globalAlpha = 0.9; ctx.lineWidth = Math.max(1, thickness * 0.4 * NEON_THIN);
  ctx.beginPath(); for (const p of segs) { ctx.moveTo(p.x, p.y); ctx.lineTo(at.x, at.y); } ctx.stroke();
  flare(ctx, at.x, at.y, color, r * 4.5, 1);
  const from = segs[0];
  if (!from) return;
  const len = Math.hypot(at.x - from.x, at.y - from.y) || 1, ux = (at.x - from.x) / len, uy = (at.y - from.y) / len;
  for (let s = 0; s < NEON_SPARKS; s++) {
    const h = hash(seed + s, Math.floor(fly * 30)), back = r * (1.5 + 5 * h), off = (hash(s, seed) - 0.5) * r * 3;
    flare(ctx, at.x - ux * back - uy * off, at.y - uy * back + ux * off, color, 1.6 + 1.4 * h, 1 - h);
  }
}

function neonLanding(ctx, k) {
  const { at, ripple, color, r } = k;
  const a = (1 - ripple) ** 1.4;
  flare(ctx, at.x, at.y, color, r * (3 + 5 * ripple), a);
  ctx.strokeStyle = color; ctx.lineCap = 'round';
  ctx.globalAlpha = a; ctx.lineWidth = Math.max(1, r * 0.4 * NEON_THIN);
  for (let q = 0; q < 4; q++) {
    const ang = q * (TAU / 4) + Math.PI / 4, d0 = r * (1 + 2 * ripple), d1 = r * (2.2 + 5 * ripple);
    ctx.beginPath(); ctx.moveTo(at.x + Math.cos(ang) * d0, at.y + Math.sin(ang) * d0);
    ctx.lineTo(at.x + Math.cos(ang) * d1, at.y + Math.sin(ang) * d1); ctx.stroke();
  }
}

// `k`: { at, pts, i, from, to, fly, ripple, color, r, thickness, seed }. Under the line: the neon tube's glow, held through
// the landing. Over it: the flying look, then the landing one. Each paints in its own save/restore.
// `point(from, to, fly)` is where the vertex sits in flight, `pace` the flight's share of the plain one, and
// `hidesVertex` keeps its mark off until it lands.
export const STROKE_LOOKS = Object.freeze({
  particles: {
    // A pen stroke: the line draws from its start to the point, quick out of the start and settling into the end.
    point: (from, to, fly) => {
      const e = 1 - (1 - fly) ** 2;
      return { x: from.x + (to.x - from.x) * e, y: from.y + (to.y - from.y) * e };
    },
    pace: 1.2,
    hidesVertex: true,
    under: null,
    over: particlesTail,
  },
  neon: {
    // A laser shot: straight at the point, at one speed, in under half the plain flight.
    point: (from, to, fly) => ({ x: from.x + (to.x - from.x) * fly, y: from.y + (to.y - from.y) * fly }),
    pace: 0.4,
    hidesVertex: false,
    under: (ctx, k) => neonTube(ctx, k, k.fly < 1 ? 1 : (1 - k.ripple) ** 1.2),
    over: (ctx, k) => (k.fly < 1 ? neonFlying(ctx, k) : neonLanding(ctx, k)),
  },
});
