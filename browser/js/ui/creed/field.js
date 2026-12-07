// The creed page's sea of light as pure math (config/creed.json `field`): seeded motes on a wavy sea surface,
// flowing towards the eye and reborn at the far end, projected in perspective onto a w×h window at a time in
// seconds. A frame is a function of time alone, so nothing accumulates. DOM-free; js/ui/creed/sea.js paints it.
import { CREED, noise } from './rules.js';
import { colorAt } from '../skin/rules.js';

export const FIELD = CREED.field;
const TAU = 2 * Math.PI;
const wrap = (v, lo, len) => lo + (((v - lo) % len) + len) % len;
const lerp = (a, b, t) => a + (b - a) * t;

// The motes' seeds: a place across the sea and in depth, a height in the slab over the surface, a size and a brightness.
export const fieldMotes = (spec = FIELD) => Array.from({ length: spec.count }, (_, i) => {
  const n = (k) => noise(i, spec.seed + k);
  return { x: (n(0) - 0.5) * spec.spread, z: lerp(spec.depth[0], spec.depth[1], n(1)), dy: (n(2) - 0.5) * spec.slab,
    size: lerp(spec.size[0], spec.size[1], n(3) ** 2), alpha: lerp(spec.alpha[0], spec.alpha[1], n(4)) };
});

// The sea's height at (x, z) at `t` s: the sum of its travelling waves.
export const surfaceAt = (x, z, t, waves = FIELD.waves) => {
  let sum = 0;
  for (const w of waves) sum += w.amp * Math.sin(w.kx * x + w.kz * z + TAU * w.hz * t);
  return sum;
};

// 0 at the far end, 1 at the eye: how far along its run a mote at depth `z` is.
export const runOf = (z, spec = FIELD) => (spec.depth[1] - z) / (spec.depth[1] - spec.depth[0]);

// One mote at `t` s on a w×h window, written into `out` (a frame's painter passes one scratch), or null off it: depth
// flows towards the eye and wraps, x drifts and wraps, the height rides the surface; projected by f / z round the
// horizon, which swells and bobs in screen space.
export const projectMote = (m, t, w, h, spec = FIELD, out = {}) => {
  const z0 = spec.depth[0], z1 = spec.depth[1], f = h * spec.focalShare;
  const z = wrap(m.z - spec.speed * t, z0, z1 - z0);
  const x = wrap(m.x + spec.drift * t, -spec.spread / 2, spec.spread);
  const run = runOf(z, spec);
  const sx = w / 2 + (x * f) / z;
  const r = (m.size * f) / z;
  if (sx < -r || sx > w + r) return null;
  const S = spec.swell, B = spec.bob;
  const lift = S.px * (1 - run) * Math.sin((TAU * sx) / S.length + TAU * S.hz * t) + B.px * Math.sin(TAU * B.hz * t);
  const sy = h * spec.horizonShare + ((spec.eye - surfaceAt(x, z, t, spec.waves) - m.dy) * f) / z - lift;
  if (sy < -r || sy > h + r) return null;
  const fade = Math.min(1, (1 - run) / spec.fadeNear, run / spec.fadeFar);
  out.x = sx; out.y = sy; out.r = r; out.alpha = m.alpha * Math.max(0, fade); out.far = 1 - run;
  return out;
};

// The colour a mote of farness `far` (0 near – 1 far) takes, cut into `sprites` steps: the sprite it is drawn with.
export const spriteIndex = (far, spec = FIELD) => Math.min(spec.sprites - 1, Math.floor(far * spec.sprites));
export const spriteColors = (spec = FIELD) =>
  Array.from({ length: spec.sprites }, (_, k) => colorAt(spec.colors, (k + 0.5) / spec.sprites));
