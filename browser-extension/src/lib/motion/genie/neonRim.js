// Where Neon's light runs (genie/neon.js): a window's rounded rim from the middle of the edge facing the opener, spans
// of it by arc length, and the seam the picture lights behind. Points are [x, y] in CSS px.
// Desktop twin: support/genie/neonPaint.cpp (neonRim, rimSpan, litRect).
import { lerp } from './neonLight.js';

// The rim's points, clockwise from the middle of the edge facing the opener (the top without one).
export function neonRim(win, side, radius = 10) {
  const { left: l, top: t } = win, r = l + win.width, b = t + win.height;
  const k = Math.min(radius, win.width / 2, win.height / 2);
  const pts = [];
  const arc = (cx, cy, a0) => {
    for (let i = 0; i <= 4; i++) {
      const a = a0 + (i / 4) * (Math.PI / 2);
      pts.push([cx + k * Math.cos(a), cy + k * Math.sin(a)]);
    }
  };
  pts.push([(l + r) / 2, t]);
  arc(r - k, t + k, -Math.PI / 2);
  pts.push([r, (t + b) / 2]);
  arc(r - k, b - k, 0);
  pts.push([(l + r) / 2, b]);
  arc(l + k, b - k, Math.PI / 2);
  pts.push([l, (t + b) / 2]);
  arc(l + k, t + k, Math.PI);
  const start = { up: 0, right: 6, down: 12, left: 18 }[side] ?? 0;
  const out = [...pts.slice(start), ...pts.slice(0, start)];
  out.push(out[0]);
  return out;
}

// The arc length at each point of `pts`, from its start.
export const lengths = (pts) => {
  const out = [0];
  for (let i = 1; i < pts.length; i++) out.push(out[i - 1] + Math.hypot(pts[i][0] - pts[i - 1][0], pts[i][1] - pts[i - 1][1]));
  return out;
};

// The point at arc length `s`, and the index of the point after it.
const pointAt = (pts, lens, s) => {
  let i = 1;
  while (i < lens.length - 1 && lens[i] < s) i++;
  const u = (s - lens[i - 1]) / (lens[i] - lens[i - 1] || 1);
  return [lerp(pts[i - 1][0], pts[i][0], u), lerp(pts[i - 1][1], pts[i][1], u), i];
};
export const rimPoint = (pts, lens, s) => pointAt(pts, lens, s).slice(0, 2);

// `pts` from arc length `a` to `b`, as a polyline.
export const rimSpan = (pts, lens, a, b) => {
  const [x0, y0, i0] = pointAt(pts, lens, a), [x1, y1, i1] = pointAt(pts, lens, b);
  return [[x0, y0], ...pts.slice(i0, i1), [x1, y1]];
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

// A window's rim, its lengths and the `beams` points spread evenly along it, kept per window: a flight paints the same
// window every frame, and a theme swap a handful of them.
const RIMS_CAP = 16;
const rims = new Map();
export function rimOf(win, side, radius, beams) {
  const key = `${win.left},${win.top},${win.width},${win.height},${side},${radius},${beams}`;
  let hit = rims.get(key);
  if (hit) return hit;
  if (rims.size >= RIMS_CAP) rims.clear();
  const rim = neonRim(win, side, radius), lens = lengths(rim), total = lens[lens.length - 1];
  const targets = Array.from({ length: beams }, (_, i) => rimPoint(rim, lens, ((i + 0.5) / beams) * total));
  hit = { rim, lens, total, targets };
  rims.set(key, hit);
  return hit;
}
