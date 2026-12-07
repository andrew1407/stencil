// The creed skin's pure rules: the gold crest mark and favicon in the accent (creed.json `logo`), the rising mote
// sheet as a seamless SVG tile (`motes.drift`), and the noise and colour ramp the sea (field.js) is drawn with.
// creed.json is a byte copy of common/config/ (tests/dataParity.test.js). Browser twins: js/ui/creed/rules.js,
// logo.js and js/ui/skin/rules.js (tests/portParityFunctions.test.js).
import CREED_DATA from './creed.json' with { type: 'json' };
import { hash } from '../motion/genie/noise.js';

export const CREED = CREED_DATA;
export const CREED_LOGO = CREED.logo;
export const OFF_TOAST = CREED.strings.off;

export const round2 = (v) => Math.round(v * 100) / 100;

// `stops` [[hex, at]…] read at t (0–1), as '#rrggbb'.
export const colorAt = (stops, t) => {
  const k = Math.max(0, stops.findIndex(([, s], n) => n === stops.length - 1 || stops[n + 1][1] >= t));
  const [c0, s0] = stops[k], [c1, s1] = stops[Math.min(k + 1, stops.length - 1)];
  const u = s1 > s0 ? Math.min(1, Math.max(0, (t - s0) / (s1 - s0))) : 0;
  const ch = (hex, o) => parseInt(hex.slice(o, o + 2), 16);
  return `#${[1, 3, 5].map((o) => Math.round(ch(c0, o) + (ch(c1, o) - ch(c0, o)) * u).toString(16).padStart(2, '0')).join('')}`;
};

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

export const svgUrl = (svg) => `url("data:image/svg+xml,${encodeURIComponent(svg)}")`;
export const sheetUrl = (spec, color) => svgUrl(sheetSvg(spec, color));

export const CREST_PATHS = CREED_LOGO.crest.map((d) => `<path d="${d}"/>`).join('');

// `%1` is the glow's accent, `%2` the crest's three shapes (drawn twice: a blurred glow, then the gold body).
export const creedLogoArt = (art, accent) => art.replaceAll('%1', accent || '#2563eb').replaceAll('%2', CREST_PATHS);

export const creedFavicon = (hex) =>
  `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">${creedLogoArt(CREED_LOGO.inner, hex)}</svg>`;
