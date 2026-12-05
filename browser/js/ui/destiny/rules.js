// The destiny skin's table (config/destiny.json) and the pure rules over it: the picture's embers and fire
// triangle in pixels, and the word's lines over the glyphs of webcore.json. DOM-free; browser only.
import DESTINY_DATA from '../../../../common/config/destiny.json' with { type: 'json' };
import { WEBCORE } from '../webcore/rules.js';
import { round2, wordLinesOf } from '../skin/rules.js';
import { hash } from '../motion/genie/noise.js';

export const DESTINY = DESTINY_DATA;
export const SKIN_NAME = 'destiny';
export const OFF_TOAST = DESTINY.strings.off;
export const PROJECT_NAME = DESTINY.strings.project;
export const IMAGE_NAME = DESTINY.strings.imageName;

const IMG = DESTINY.image;
// A stable 0–1 noise per index: every paint draws the same embers.
export const noise = (i, salt) => hash(i + 1, salt);
const lerp = (a, b, t) => a + (b - a) * t;
const at = (cx, cy, a, r) => [cx + r * Math.cos(a), cy + r * Math.sin(a)];

// `stops` [[hex, at]…] read at t (0–1), as '#rrggbb'.
export const colorAt = (stops, t) => {
  const k = Math.max(0, stops.findIndex(([, s], n) => n === stops.length - 1 || stops[n + 1][1] >= t));
  const [c0, s0] = stops[k], [c1, s1] = stops[Math.min(k + 1, stops.length - 1)];
  const u = s1 > s0 ? Math.min(1, Math.max(0, (t - s0) / (s1 - s0))) : 0;
  const ch = (hex, o) => parseInt(hex.slice(o, o + 2), 16);
  return `#${[1, 3, 5].map((o) => Math.round(lerp(ch(c0, o), ch(c1, o), u)).toString(16).padStart(2, '0')).join('')}`;
};

// An ember: a glowing ellipse at (x, y), `len` along its heading `rot` (radians) and `wid` across.
const ember = (x, y, len, wid, rot, alpha, color) =>
  ({ x: round2(x), y: round2(y), len: round2(len), wid: round2(wid), rot: round2(rot), alpha: round2(alpha), color });

// The burst: embers thick and big by the eye, thinning and shrinking outward, each aimed off the outward ray so the
// whole flows round in a swirl.
export const burstEmbers = (w, h) => {
  const B = IMG.burst, cx = w * B.cxShare, cy = h * B.cyShare, R = h * B.rShare, r0 = h * B.innerShare;
  return Array.from({ length: B.count }, (_, i) => {
    const n = (k) => noise(i, B.seed + k);
    const a = n(0) * 2 * Math.PI, t = n(1) ** 1.35, r = lerp(r0, R, t), heat = 1 - t;
    const [x, y] = at(cx, cy, a, r);
    return ember(x, y, lerp(B.length[0], B.length[1], n(2) * (0.35 + 0.65 * heat)), lerp(B.width[0], B.width[1], n(3) * (0.4 + 0.6 * heat)),
      a + B.swirl + (n(4) - 0.5) * 2 * B.jitter, lerp(B.alpha[0], B.alpha[1], n(5)) * (0.45 + 0.55 * heat), colorAt(B.colors, t));
  });
};

// The fire triangle, pointing up round the burst's centre (dropped a little, so it sits in the burst's eye): its
// outer and inner corners, the band between them `bandShare` of its radius thick.
export const sigilTriangle = (w, h) => {
  const B = IMG.burst, S = IMG.sigil;
  const cx = w * B.cxShare, cy = h * (B.cyShare + S.dropShare), R = h * S.rShare, band = R * S.bandShare;
  const corners = (r) => [-90, 30, 150].map((d) => at(cx, cy, (d * Math.PI) / 180, r).map(round2));
  return { cx: round2(cx), cy: round2(cy), R: round2(R), outer: corners(R), inner: corners(R - 2 * band) };
};

// The swirl inside the triangle: embers on a spiral round its centre, hottest at its heart, each aimed along it.
export const swirlEmbers = (w, h) => {
  const { cx, cy, R } = sigilTriangle(w, h), W = IMG.sigil.swirl, reach = R * (1 - 2 * IMG.sigil.bandShare) * 0.8;
  return Array.from({ length: W.count }, (_, i) => {
    const n = (k) => noise(i, W.seed + k);
    const t = n(1), a = n(0) * 2 * Math.PI + t * 2.6, [x, y] = at(cx, cy, a, reach * lerp(0.08, 1, t));
    return ember(x, y, lerp(W.length[0], W.length[1], n(2)), lerp(W.width[0], W.width[1], n(3)), a + Math.PI / 2 + 0.35,
      lerp(W.alpha[0], W.alpha[1], n(4)), colorAt(W.colors, t));
  });
};

// The word as closed, locked, filled lines across the top of a w×h image, in red with a dark rim.
export const wordLines = (w, h) => wordLinesOf(w, h, WEBCORE.word, DESTINY.word);
