// The creed skin's table (config/creed.json) and the pure rules over it: the page's rising mote sheet as a
// seamless SVG tile, the picture's sea of motes in perspective, its haze and bokeh in pixels, and the word's lines
// over the glyphs of webcore.json. DOM-free; desktop twin:
// support/creed/rules.hpp.
import CREED_DATA from '../../../../common/config/creed.json' with { type: 'json' };
import { WEBCORE } from '../webcore/rules.js';
import { round2, wordLinesOf, colorAt } from '../skin/rules.js';
import { hash } from '../motion/genie/noise.js';

export const CREED = CREED_DATA;
export const SKIN_NAME = 'creed';
export const OFF_TOAST = CREED.strings.off;
export const PROJECT_NAME = CREED.strings.project;
export const IMAGE_NAME = CREED.strings.imageName;

const IMG = CREED.image;
// A stable 0–1 noise per index: every paint draws the same motes.
export const noise = (i, salt) => hash(i + 1, salt);
const lerp = (a, b, t) => a + (b - a) * t;
const span = ([a, b], t) => lerp(a, b, t);

// A sheet's discs in its `tile` px square, each near an edge repeated across it, so the tile wraps without a seam.
export const sheetDiscs = (spec) => {
  const { tile, count, seed } = spec;
  const discs = [];
  for (let i = 0; i < count; i++) {
    const n = (k) => noise(i, seed + k);
    const x = n(0) * tile, y = n(1) * tile, r = span(spec.r, n(2) ** 2), a = span(spec.alpha, n(3));
    const reach = r + 3 * (spec.blur || 0);
    for (const dx of [-tile, 0, tile]) {
      for (const dy of [-tile, 0, tile]) {
        const cx = x + dx, cy = y + dy;
        if (cx + reach < 0 || cx - reach > tile || cy + reach < 0 || cy - reach > tile) continue;
        discs.push({ x: round2(cx), y: round2(cy), r: round2(r), alpha: round2(a) });
      }
    }
  }
  return discs;
};

// A sheet as an SVG document: its discs in `color`, softened by `blur` px.
export const sheetSvg = (spec, color = CREED.motes.color) => {
  const { tile, blur } = spec;
  const discs = sheetDiscs(spec).map((d) => `<circle cx="${d.x}" cy="${d.y}" r="${d.r}" fill-opacity="${d.alpha}"/>`).join('');
  const filter = blur ? `<filter id="b" x="-50%" y="-50%" width="200%" height="200%"><feGaussianBlur stdDeviation="${blur}"/></filter>` : '';
  return `<svg xmlns="http://www.w3.org/2000/svg" width="${tile}" height="${tile}">${filter}`
    + `<g fill="${color}"${blur ? ' filter="url(#b)"' : ''}>${discs}</g></svg>`;
};

// A sine `amplitude` px high round `mid`, two `tile` px wavelengths long from `phase`, as a polyline's points.
export const wavePoints = (tile, mid, amplitude, phase = 0, steps = 48) =>
  Array.from({ length: 2 * steps + 1 }, (_, i) => {
    const x = (i * tile) / steps;
    return [round2(x), round2(mid + amplitude * Math.sin((2 * Math.PI * x) / tile + phase))];
  });

export const svgUrl = (svg) => `url("data:image/svg+xml,${encodeURIComponent(svg)}")`;
export const sheetUrl = (spec, color) => svgUrl(sheetSvg(spec, color));

// The sea: motes on a ground plane below the eye, depth log-spread over `depth` (near → far), each projected by
// 1 / depth towards the horizon and the centre line; only those landing on the picture are kept, far ones drawn first.
export const seaMotes = (w, h) => {
  const S = IMG.sea, hy = h * IMG.horizonShare, [z0, z1] = S.depth;
  const motes = [];
  for (let i = 0; i < S.count; i++) {
    const n = (k) => noise(i, S.seed + k);
    const t = n(0), z = z0 * (z1 / z0) ** t, k = z0 / z;
    const x = w / 2 + (n(1) * 2 - 1) * S.spread * k * (w / 2) / 2.4;
    const y = hy + (h - hy) * 1.08 * k;
    if (x < 0 || x > w || y > h) continue;
    motes.push({ x: round2(x), y: round2(y), r: round2(Math.max(0.35, S.size[1] * k * (0.4 + 0.6 * n(2))) + S.size[0] * 0.5),
      alpha: round2(span(S.alpha, n(3)) * (0.55 + 0.45 * t)), color: colorAt(S.colors, t), t: round2(t) });
  }
  return motes.sort((a, b) => b.t - a.t);
};

// Seeded soft discs: `rShare` of the height (haze) or `r` px (bokeh) wide, at `yShare` of the height.
const scatter = (w, h, spec, radius) => Array.from({ length: spec.count }, (_, i) => {
  const n = (k) => noise(i, spec.seed + k);
  return { x: round2(n(0) * w), y: round2(span(spec.yShare, n(1)) * h), r: round2(radius(n(2))), alpha: round2(span(spec.alpha, n(3))) };
});
export const hazeBlobs = (w, h) => scatter(w, h, IMG.haze, (t) => span(IMG.haze.rShare, t) * h);
export const bokehDiscs = (w, h) => scatter(w, h, IMG.bokeh, (t) => span(IMG.bokeh.r, t ** 1.6));

// The word as closed, locked, filled lines across the top of a w×h image, in pale gold.
export const wordLines = (w, h) => wordLinesOf(w, h, WEBCORE.word, CREED.word);
