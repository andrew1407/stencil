// Pure point-list geometry: bbox centre, rotate, mirror. Each is the shared C++ core (wasm)
// op with the JS body as the reference + fallback — a wasm-parity surface, keep both identical.
import { core } from '../abi/stencilCore.js';
import constants from '../../../../common/config/constants.json' with { type: 'json' };

export const bboxCenterOf = (pts) => {
  const bboxCenter = core.op('boundingBoxCenter');
  if (bboxCenter) return bboxCenter(pts);
  let minX = Infinity; let minY = Infinity; let maxX = -Infinity; let maxY = -Infinity;
  for (const p of pts) {
    if (p.x < minX) minX = p.x;
    if (p.x > maxX) maxX = p.x;
    if (p.y < minY) minY = p.y;
    if (p.y > maxY) maxY = p.y;
  }
  return { x: (minX + maxX) / 2, y: (minY + maxY) / 2 };
};

export const rotatePointsAbout = (pts, cx, cy, angle) => {
  const rotate = core.op('rotatePoints');
  if (rotate) { rotate(pts, cx, cy, angle); return; }
  const cos = Math.cos(angle);
  const sin = Math.sin(angle);
  pts.forEach((p) => {
    const dx = p.x - cx;
    const dy = p.y - cy;
    p.x = cx + dx * cos - dy * sin;
    p.y = cy + dx * sin + dy * cos;
  });
};

const EDGE_EPS = 1e-6;              // image px of float slack at the edge
const SWEEP_STEP = Math.PI / 180;   // 1°
const BISECT_STEPS = 40;
const FULL_TURN = 2 * Math.PI;
const inBounds = (x, y, w, h) => x >= -EDGE_EPS && x <= w + EDGE_EPS && y >= -EDGE_EPS && y <= h + EDGE_EPS;
const staysInside = (pts, cx, cy, angle, w, h) => {
  const cos = Math.cos(angle);
  const sin = Math.sin(angle);
  for (const p of pts) {
    if (!inBounds(p.x, p.y, w, h)) continue;
    const dx = p.x - cx;
    const dy = p.y - cy;
    if (!inBounds(cx + dx * cos - dy * sin, cy + dx * sin + dy * cos, w, h)) return false;
  }
  return true;
};

// The part of `angle` (same sign) that sweeps no point from inside [0, w] × [0, h] out of it.
export const clampRotationAngleJS = (pts, cx, cy, angle, w, h) => {
  if (!(w > 0) || !(h > 0) || !Number.isFinite(angle) || angle === 0) return angle;
  // Rotation is periodic: a point that leaves does so within the first full turn.
  const sweep = Math.abs(angle) > FULL_TURN ? Math.sign(angle) * FULL_TURN : angle;
  const n = Math.max(1, Math.ceil(Math.abs(sweep) / SWEEP_STEP));
  for (let k = 1; k <= n; k++) {
    let hi = sweep * k / n;
    if (staysInside(pts, cx, cy, hi, w, h)) continue;
    let lo = sweep * (k - 1) / n;
    for (let i = 0; i < BISECT_STEPS; i++) {
      const mid = (lo + hi) / 2;
      if (staysInside(pts, cx, cy, mid, w, h)) lo = mid;
      else hi = mid;
    }
    return lo;
  }
  return angle;
};

export const clampRotationAngle = (pts, cx, cy, angle, w, h) => {
  const clamp = core.op('clampRotation');
  return clamp ? clamp(pts, cx, cy, angle, w, h) : clampRotationAngleJS(pts, cx, cy, angle, w, h);
};

// Horizontal flips x' = 2cx - x, vertical y' = 2cy - y.
export const flipPointsAbout = (pts, horizontal, cx, cy) => {
  const flip = core.op('flipPoints');
  if (flip) { flip(pts, horizontal, cx, cy); return; }
  pts.forEach((p) => {
    if (horizontal) p.x = 2 * cx - p.x;
    else p.y = 2 * cy - p.y;
  });
};

// Would a point at (x, y) land on the stroke's first point, closing it?
export const shouldCloseShape = (points, x, y, pointSize) => {
  const fn = core.op('shouldCloseShape');
  if (fn) return fn(points, { x, y }, pointSize);
  if (points.length < 3) return false;
  const p0 = points[0];
  return Math.hypot(p0.x - x, p0.y - y) <= pointSize + constants.HIT.closeSlackPx;
};
