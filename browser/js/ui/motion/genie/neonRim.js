// Where Neon's light runs (genie/neon.js): a window's rounded rim from the middle of the edge facing the opener, spans
// of it by arc length, and the seam the picture lights behind. Points are [x, y] in CSS px; a frame loop walks an
// arc, the same points as flat typed arrays. Desktop twin: support/genie/neonPaint.cpp (neonRim, rimSpan, litRect).
import { clamp01, flare, lerp, strokeLayers } from './neonLight.js';

// A rim is 24 points: an edge's middle and a five-point corner, four times, closed by its first again.
const RIM_PTS = 24;
const START = Object.freeze({ up: 0, right: 6, down: 12, left: 18 });
const RIM = new Float64Array(2 * (RIM_PTS + 1));   // the rim neonRim and rimArms are read from, [x0, y0, x1, y1, …]
// The rim's points into RIM, clockwise from the middle of the edge facing the opener (the top without one).
const traceRim = (win, side, radius) => {
  const { left: l, top: t } = win, r = l + win.width, b = t + win.height;
  const k = Math.min(radius, win.width / 2, win.height / 2);
  const shift = START[side] ?? 0;
  let n = 0;
  const put = (x, y) => { const at = (n++ - shift + RIM_PTS) % RIM_PTS; RIM[2 * at] = x; RIM[2 * at + 1] = y; };
  const arc = (cx, cy, a0) => {
    for (let i = 0; i <= 4; i++) {
      const a = a0 + (i / 4) * (Math.PI / 2);
      put(cx + k * Math.cos(a), cy + k * Math.sin(a));
    }
  };
  put((l + r) / 2, t);
  arc(r - k, t + k, -Math.PI / 2);
  put(r, (t + b) / 2);
  arc(r - k, b - k, 0);
  put((l + r) / 2, b);
  arc(l + k, b - k, Math.PI / 2);
  put(l, (t + b) / 2);
  arc(l + k, t + k, Math.PI);
  RIM[2 * RIM_PTS] = RIM[0]; RIM[2 * RIM_PTS + 1] = RIM[1];
};

// The rim's points, clockwise from the middle of the edge facing the opener (the top without one), closed.
export function neonRim(win, side, radius = 10) {
  traceRim(win, side, radius);
  return Array.from({ length: RIM_PTS + 1 }, (_, i) => [RIM[2 * i], RIM[2 * i + 1]]);
}

// `arc`'s arc lengths and total from its xy.
const measure = (arc) => {
  const { xy, at } = arc;
  for (let i = 1; i < at.length; i++) at[i] = at[i - 1] + Math.hypot(xy[2 * i] - xy[2 * i - 2], xy[2 * i + 1] - xy[2 * i - 1]);
  arc.total = at.length ? at[at.length - 1] : 0;
  return arc;
};
// A polyline as flat arrays for a frame loop: xy = [x0, y0, x1, y1, …], at[i] = the arc length up to point i.
export const arcOf = (pts) => {
  const n = pts.length, xy = new Float64Array(2 * n);
  for (let i = 0; i < n; i++) { xy[2 * i] = pts[i][0]; xy[2 * i + 1] = pts[i][1]; }
  return measure({ xy, at: new Float64Array(n), total: 0 });
};

// The first point at or past arc length `s`, never the arc's own first: the end of the segment `s` lies on.
const after = (arc, s) => {
  const last = arc.at.length - 1;
  let i = 1;
  while (i < last && arc.at[i] < s) i++;
  return i;
};
// The point at arc length `s`, written to out[o], out[o + 1].
export const arcPoint = (arc, s, out, o = 0, i = after(arc, s)) => {
  const { xy, at } = arc, u = (s - at[i - 1]) / (at[i] - at[i - 1] || 1);
  out[o] = lerp(xy[2 * i - 2], xy[2 * i], u);
  out[o + 1] = lerp(xy[2 * i - 1], xy[2 * i + 1], u);
  return out;
};

const END = new Float64Array(2);
// Adds `arc` from arc length `a` to `b` to the context's path, allocating nothing.
export const spanTo = (ctx, arc, a, b) => {
  const { xy } = arc, i0 = after(arc, a), i1 = after(arc, b);
  arcPoint(arc, a, END, 0, i0);
  ctx.moveTo(END[0], END[1]);
  for (let i = i0; i < i1; i++) ctx.lineTo(xy[2 * i], xy[2 * i + 1]);
  arcPoint(arc, b, END, 0, i1);
  ctx.lineTo(END[0], END[1]);
};
// Adds the whole of `arc` to the context's path.
export const arcTo = (ctx, { xy }) => {
  ctx.moveTo(xy[0], xy[1]);
  for (let i = 2; i < xy.length; i += 2) ctx.lineTo(xy[i], xy[i + 1]);
};

const TIP = new Float64Array(2);
// Each of `arcs` traced from its start to `k` (0–1) of its length as light: `layers` at `alpha`, `width` wide, and while
// the trace runs a flare `tip` px round its hot end (0, none).
export function traceArcs(ctx, arcs, k, color, alpha, layers, width = 1, tip = 0) {
  for (const arc of arcs) {
    const to = arc.total * clamp01(k);
    if (alpha > 0) { ctx.beginPath(); spanTo(ctx, arc, 0, to); strokeLayers(ctx, color, alpha, layers, width); }
    if (tip > 0 && k < 1) { arcPoint(arc, to, TIP); flare(ctx, TIP[0], TIP[1], color, tip, 1); }
  }
}

// A box's rim ({ x, y, w, h }) as the two arcs a control's light traces: out of the middle of its left edge, one
// over the top (rim points 0–13) and one underneath (24 back to 13), meeting on the right. `into` is refilled in place.
const HALF = Math.ceil((RIM_PTS + 1) / 2);
const arcOfLength = (n) => ({ xy: new Float64Array(2 * n), at: new Float64Array(n), total: 0 });
export const rimArms = (r, radius, into = [arcOfLength(HALF + 1), arcOfLength(RIM_PTS + 1 - HALF)]) => {
  traceRim({ left: r.x, top: r.y, width: r.w, height: r.h }, 'left', radius);
  const [over, under] = into;
  over.xy.set(RIM.subarray(0, 2 * (HALF + 1)));
  for (let i = 0, j = RIM_PTS; j >= HALF; i++, j--) { under.xy[2 * i] = RIM[2 * j]; under.xy[2 * i + 1] = RIM[2 * j + 1]; }
  measure(over);
  measure(under);
  return into;
};

// The part of the window lit `w` of the way from the edge facing the opener, as [x, y, width, height].
export const litRect = (win, side, w) => {
  const { left: l, top: t, width: W, height: H } = win;
  switch (side) {
    case 'down': return [l, t + H * (1 - w), W, H * w];
    case 'left': return [l, t, W * w, H];
    case 'right': return [l + W * (1 - w), t, W * w, H];
    default: return [l, t, W, H * w];
  }
};

// The seam at the lit part's front, across the window.
export const seamLine = (win, side, w) => {
  const { left: l, top: t, width: W, height: H } = win;
  switch (side) {
    case 'down': return [[l, t + H * (1 - w)], [l + W, t + H * (1 - w)]];
    case 'left': return [[l + W * w, t], [l + W * w, t + H]];
    case 'right': return [[l + W * (1 - w), t], [l + W * (1 - w), t + H]];
    default: return [[l, t + H * w], [l + W, t + H * w]];
  }
};

// A window's rim as an arc and the `beams` points spread evenly along it ([x0, y0, x1, y1, …]), kept per window:
// a flight paints the same window every frame (found again without building its key), a theme swap a handful.
const RIMS_CAP = 16;
const rims = new Map();
let newest = null;
export function rimOf(win, side, radius, beams) {
  const n = newest;
  if (n && n.left === win.left && n.top === win.top && n.width === win.width && n.height === win.height
      && n.side === side && n.radius === radius && n.beams === beams) return n;
  const key = `${win.left},${win.top},${win.width},${win.height},${side},${radius},${beams}`;
  let hit = rims.get(key);
  if (!hit) {
    if (rims.size >= RIMS_CAP) rims.clear();
    const arc = arcOf(neonRim(win, side, radius)), targets = new Float64Array(2 * beams);
    for (let i = 0; i < beams; i++) arcPoint(arc, ((i + 0.5) / beams) * arc.total, targets, 2 * i);
    hit = { arc, targets, left: win.left, top: win.top, width: win.width, height: win.height, side, radius, beams };
    rims.set(key, hit);
  }
  newest = hit;
  return hit;
}
