// The retrowave skin's table (config/retrowave.json) and the pure rules over it: the picture's stars, sun slits,
// wireframe ridges, palms and floor grid in pixels, and the word's lines over the glyphs of webcore.json.
// DOM-free; desktop twin support/retrowave/ (the extension wears the skin without the picture).
import RETROWAVE_DATA from '../../../../common/config/retrowave.json' with { type: 'json' };
import { WEBCORE } from '../webcore/rules.js';
import { round2, wordLinesOf } from '../skin/rules.js';
import { hash } from '../motion/genie/noise.js';

export const RETROWAVE = RETROWAVE_DATA;
export const SKIN_NAME = 'retrowave';
export const OFF_TOAST = RETROWAVE.strings.off;
export const PROJECT_NAME = RETROWAVE.strings.project;
export const IMAGE_NAME = RETROWAVE.strings.imageName;

const IMG = RETROWAVE.image;
// A stable 0–1 noise per index: every paint scatters the same sky.
export const noise = (i, salt) => hash(i + 1, salt);

export const horizonY = (h) => round2(h * IMG.horizonShare);

export const starPoints = (w, h) => {
  const { count, seed, maxShare } = IMG.stars;
  return Array.from({ length: count }, (_, i) => ({
    x: round2(noise(i, seed) * w), y: round2(noise(i, seed + 1) * h * maxShare),
    r: round2(0.4 + noise(i, seed + 2) * 1.2), alpha: round2(0.25 + noise(i, seed + 3) * 0.75),
  }));
};

export const sunDisc = (w, h) => {
  const { cxShare, cyShare, rShare } = IMG.sun;
  return { cx: round2(w * cxShare), cy: round2(h * cyShare), r: round2(h * rShare) };
};

// The slits across the sun's foot, from bandFromShare of the disc down: each one thicker than the last.
export const sunBands = (w, h) => {
  const { bands, bandFromShare, bandMinShare, bandMaxShare } = IMG.sun;
  const { cy, r } = sunDisc(w, h);
  const top = cy - r + 2 * r * bandFromShare, span = cy + r - top;
  return Array.from({ length: bands }, (_, i) => {
    const t = bands > 1 ? i / (bands - 1) : 0;
    const thick = h * (bandMinShare + (bandMaxShare - bandMinShare) * t);
    return { y: round2(top + span * ((i + 0.5) / bands) - thick / 2), h: round2(thick) };
  });
};

// A ridge as low-poly wireframe: its outline down to its base (the lowest of its ends), and the struts — a drop from
// each peak to the base, a diagonal from each peak to the next one's foot, and one up from the foot between them.
export const ridgeWire = (ridge, w, h) => {
  const peaks = ridge.map(([x, y]) => ({ x: round2(x * w), y: round2(y * h) }));
  const base = Math.max(peaks[0].y, peaks.at(-1).y, horizonY(h));
  const feet = peaks.map((p) => ({ x: p.x, y: base }));
  const outline = [feet[0], ...peaks, feet.at(-1)];
  const wires = [];
  peaks.forEach((p, i) => {
    if (p.y < base) wires.push([p, feet[i]]);
    if (i) wires.push([p, feet[i - 1]], [peaks[i - 1], { x: round2((p.x + peaks[i - 1].x) / 2), y: base }]);
  });
  return { outline, peaks, wires, base };
};

// A small neon palm: a leaning trunk from its foot to its crown, and fronds drooping round it, all as polylines.
export const palmShape = ({ xShare, yShare, hShare, lean }, w, h) => {
  const { fronds, frondShare } = IMG.palm;
  const foot = { x: xShare * w, y: yShare * h }, tall = h * hShare;
  const crown = { x: foot.x + lean * w, y: foot.y - tall };
  const trunk = Array.from({ length: 7 }, (_, i) => {
    const t = i / 6;
    return { x: round2(foot.x + (crown.x - foot.x) * t * t), y: round2(foot.y - tall * t) };
  });
  const reach = w * frondShare;
  const leaves = Array.from({ length: fronds }, (_, f) => {
    const ang = Math.PI * (1.08 + (0.84 * f) / (fronds - 1));
    return Array.from({ length: 7 }, (_, i) => {
      const t = i / 6;
      return { x: round2(crown.x + Math.cos(ang) * reach * t),
               y: round2(crown.y + Math.sin(ang) * reach * 0.5 * t + reach * 0.55 * t * t) };
    });
  });
  return { trunk, leaves, crown: { x: round2(crown.x), y: round2(crown.y) } };
};

// The floor: rows easing in toward the horizon (squared spacing reads as depth), and rays from the vanishing point
// to evenly spread feet three widths across, the `centerRays` nearest the middle marked to be drawn in the centre colour.
export const floorGrid = (w, h) => {
  const { rows, cols, centerRays } = IMG.grid;
  const top = horizonY(h), depth = h - top, vx = w / 2;
  const ys = Array.from({ length: rows }, (_, i) => round2(top + depth * ((i + 1) / rows) ** 2));
  const mid = cols / 2;
  const rays = Array.from({ length: cols + 1 }, (_, i) => ({
    x0: vx, y0: top, x1: round2(-w + (3 * w * i) / cols), y1: h, center: Math.abs(i - mid) <= centerRays / 2,
  }));
  return { ys, rays };
};

// The neon triangle outlines at the picture's edges.
export const edgeTriangles = (w, h) => IMG.triangles.shapes.map((pts) => pts.map(([x, y]) => ({ x: round2(x * w), y: round2(y * h) })));

// The word as closed, locked, filled lines across the top of a w×h image, one neon colour each.
export const wordLines = (w, h) => wordLinesOf(w, h, WEBCORE.word, RETROWAVE.word);
