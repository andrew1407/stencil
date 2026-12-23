// The image turn: a rigid motion of the shown (cropped) picture, applied after the crop, at the crop's
// size — shown = R(degrees)(source - c) + c + (dx, dy). Port of core/geometry/turnGeometry; both walk
// common/fixtures/geometry/turn.json. Degrees run clockwise on screen, in (-180, 180].
import { bboxCenterOf, clampRotationAngle, rotatePointsAbout } from '../line/transforms.js';

const TURN_EPS = 1e-9;   // degrees or px below which a turn is none
const radians = (deg) => deg * Math.PI / 180;
const tidy = (v) => (Math.abs(v) < TURN_EPS ? 0 : v);

export const NO_TURN = Object.freeze({ degrees: 0, dx: 0, dy: 0 });

export const isTurned = (t) => !!t
  && (Math.abs(t.degrees) >= TURN_EPS || Math.abs(t.dx) >= TURN_EPS || Math.abs(t.dy) >= TURN_EPS);

// C's fmod keeps the dividend's sign, as JS % does.
export const normalizeDegrees = (deg) => {
  if (!Number.isFinite(deg)) return 0;
  let d = deg % 360;
  if (d <= -180) d += 360;
  else if (d > 180) d -= 360;
  return tidy(d);
};

// R(t + a) about p: d' = R(a)(c + d - p) + p - c.
export const turnAbout = (t, degrees, px, py, w, h) => {
  const a = radians(degrees);
  const cos = Math.cos(a), sin = Math.sin(a);
  const cx = w / 2, cy = h / 2;
  const vx = cx + t.dx - px, vy = cy + t.dy - py;
  return { degrees: normalizeDegrees(t.degrees + degrees), dx: tidy(vx * cos - vy * sin + px - cx),
    dy: tidy(vx * sin + vy * cos + py - cy) };
};

// A quarter turn commutes with R, so only the shift turns with the picture.
export const turnQuarter = (t, clockwise) => (clockwise
  ? { degrees: t.degrees, dx: tidy(-t.dy), dy: t.dx }
  : { degrees: t.degrees, dx: t.dy, dy: tidy(-t.dx) });

// A mirror conjugates R(a) into R(-a).
export const turnMirror = (t) => ({ degrees: normalizeDegrees(-t.degrees), dx: tidy(-t.dx), dy: t.dy });

export const turnSource = (t, x, y, w, h) => {
  const a = radians(t.degrees);
  const cos = Math.cos(a), sin = Math.sin(a);
  const cx = w / 2, cy = h / 2;
  const vx = x - cx - t.dx, vy = y - cy - t.dy;
  return { x: vx * cos + vy * sin + cx, y: -vx * sin + vy * cos + cy };
};

// One turn edit: the angle stopped where an in-bounds line point would leave w × h, then the lines
// and the turn turned by it. Returns { applied, turn }; the lines move in place.
export const turnEdit = (lines, t, degrees, px, py, w, h) => {
  if (!Number.isFinite(degrees) || degrees === 0 || !Number.isFinite(px) || !Number.isFinite(py)) return { applied: 0, turn: t };
  const all = lines.flatMap((l) => l?.points ?? []);
  const rad = radians(degrees);
  const allowed = clampRotationAngle(all, px, py, rad, w, h);
  const applied = allowed === rad ? degrees : allowed * 180 / Math.PI;   // unclamped: exact, no round trip
  if (applied === 0) return { applied: 0, turn: t };
  for (const l of lines) if (l?.points) rotatePointsAbout(l.points, px, py, radians(applied));
  return { applied, turn: turnAbout(t, applied, px, py, w, h) };
};

// One line's points turned alone about `at`, their bbox centre when null, stopped as turnEdit stops.
export const rotateLineEdit = (points, degrees, at, w, h) => {
  const p = at ?? bboxCenterOf(points);
  return turnEdit([{ points }], NO_TURN, degrees, p.x, p.y, w, h).applied;
};
