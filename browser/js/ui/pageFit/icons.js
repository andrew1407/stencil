// ── The page-fit modes' and anchors' icons ───────────────────────────────
// One inline-SVG glyph per PAGE_FIT mode and anchor (constants.json) for the toolbar dropdowns,
// drawn like the motion-mode glyphs; their parts carry the classes css/animations/pageFit.css
// plays on hover. The desktop paints the same shapes with QPainter.
import { PAGE_ANCHORS } from '../../core/parse/pageFit.js';
import constants from '../../../../common/config/constants.json' with { type: 'json' };

const svg = (cls, body) =>
  `<svg class="pf-icon ${cls}" viewBox="0 0 16 16" width="16" height="16" aria-hidden="true" ` +
  'fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round">' +
  body + '</svg>';

// The crop square (10 units at 3,3) as eight 3-unit dashes, an L on each corner and one centred
// on each side (3 on, 2 off from 1.5 before the top-left), drawn clockwise one after another.
export const CROP_DASH = '3 2';
const CROP_CORNERS = [[3, 3], [13, 3], [13, 13], [3, 13], [3, 3]];
// A 5 × 5 inner square's dash: 8 even periods round its 20-unit perimeter.
export const INNER_DASH = '1.5 1';
// One arrow shaft, the centre (8,8) out to (5.5,10.5) or (10.5,5.5): 2.5·√2.
export const FIT_SHAFT_LEN = 3.6;
export const PAGE_RECTS = Object.freeze({
  portrait: { x: 4, y: 1.5, w: 8, h: 13 },
  landscape: { x: 1.5, y: 4, w: 13, h: 8 },
});
// The anchor glyph: a 12-unit frame at 2, the 5-unit square inset 1.5, so it travels 3.5 … 7.5.
const FRAME = { x: 2, size: 12, inset: 1.5, inner: 5 };
export const anchorSquare = (anchor) => {
  const [ax, ay] = constants.PAGE_FIT.anchors[anchor] || constants.PAGE_FIT.anchors.center;
  const lo = FRAME.x + FRAME.inset, span = FRAME.size - 2 * FRAME.inset - FRAME.inner;
  return { x: lo + span * ax, y: lo + span * ay };
};

const pointAt = (at) => {
  const d = (at + 40) % 40, side = Math.min(3, Math.floor(d / 10)), k = d - side * 10;
  const [[x0, y0], [x1, y1]] = [CROP_CORNERS[side], CROP_CORNERS[side + 1]];
  return [x0 + (x1 - x0) * k / 10, y0 + (y1 - y0) * k / 10];
};
export const cropDashPath = (i) => {
  const from = 5 * i - 1.5, to = from + 3, corner = Math.ceil(from / 10) * 10;
  const pts = [from, ...(corner < to ? [corner] : []), to].map(pointAt);
  return 'M' + pts.map(([x, y]) => `${x} ${y}`).join(' L');
};
const cropDash = (i) =>
  `<path class="pf-dash" style="--i:${i}" d="${cropDashPath(i)}" pathLength="1" stroke-dasharray="1 1"/>`;

const rect = ({ x, y, w, h }, extra = '') => `<rect${extra} x="${x}" y="${y}" width="${w}" height="${h}"/>`;
const inner = (x, y) => rect({ x, y, w: 5, h: 5 }, ` class="pf-inner" stroke-dasharray="${INNER_DASH}"`);
const shaft = (to) => `<path class="pf-shaft" d="M8 8 L${to}" stroke-dasharray="${FIT_SHAFT_LEN}"/>`;
const ARROWS = shaft('5.5 10.5') + shaft('10.5 5.5') +
  '<path class="pf-head" d="M5.5 8.3 V10.5 H7.7"/><path class="pf-head" d="M8.3 5.5 H10.5 V7.7"/>';
const fit = (orient) => svg(`pf-fit pf-${orient}`, rect(PAGE_RECTS[orient]) + ARROWS);
const place = (orient) => svg(`pf-place pf-${orient}`, rect(PAGE_RECTS[orient]) + inner(5.5, 5.5));

export const PAGE_FIT_ICONS = Object.freeze({
  crop: svg('pf-crop', `<g stroke-linecap="butt">${Array.from({ length: 8 }, (_, i) => cropDash(i)).join('')}</g>`),
  fitPortrait: fit('portrait'),
  fitLandscape: fit('landscape'),
  placePortrait: place('portrait'),
  placeLandscape: place('landscape'),
});

export const PAGE_ANCHOR_ICONS = Object.freeze(Object.fromEntries(PAGE_ANCHORS.map((a) => {
  const { x, y } = anchorSquare(a);
  return [a, svg(`pf-anchor pf-a-${a}`, rect({ x: FRAME.x, y: FRAME.x, w: FRAME.size, h: FRAME.size }) + inner(x, y))];
})));

// The icon for a value, or '' for one that has none (a stale stored key).
export const pageFitIcon = (fit) => PAGE_FIT_ICONS[fit] || '';
export const pageAnchorIcon = (anchor) => PAGE_ANCHOR_ICONS[anchor] || '';
