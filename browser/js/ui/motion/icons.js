// ── The motion modes' icons ───────────────────────────────────────────────
// One inline-SVG glyph per interface-motion mode (prefs.js MOTION_MODES) for the Visuals
// dropdown. Their parts carry the classes the row's hover animates (css/animations/motionModes.css).
// Byte-pinned to browser-extension/src/lib/icons.js; the desktop paints the same shapes
// with QPainter (support/icon/motionIcons.hpp).
import { genieTravel, GENIE_PINCH_END, GENIE_BEND } from './genie/warp.js';

const svg = (mode, body) =>
  `<svg class="mm-icon mm-${mode}" viewBox="0 0 16 16" width="16" height="16" aria-hidden="true" ` +
  'fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round">' +
  body + '</svg>';

// The line's length (the diagonal between the two points), the dash the hover redraws.
export const NONE_LINE_LEN = 11.4;
// The Transition glyph's arrow shaft, drawn from its bottom-left end on hover before its head shows.
export const TRANSITION_SHAFT_LEN = 9.9;
// The Sliding glyph IS the genie: the warp (motion/genie/warp.js) drawn at the 16-unit scale, a window
// poured out of a dock line. On hover it plays the window flight's own curve (warp travel + OutSine) from
// in the dock (p 1) to GENIE_GLYPH_REST_P, the bent pour it rests at; the desktop draws the same outline
// (support/icon/motionIconPainters.hpp paintSlide).
export const GENIE_GLYPH_REST_P = 0.3;
const GLYPH_WIN = { left: 3, top: 2.5, width: 10, height: 8 };
const GLYPH_DOCK = { left: 10, top: 13.2, width: 2.4, height: 1.2 };
const GLYPH_ROWS = 8;
// The outline at warp progress `p` (0 = the whole window, 1 = in the dock): left side down, right side up.
export const genieGlyphPath = (p) => {
  const pinch = Math.min(1, Math.max(0, p / GENIE_PINCH_END));
  const lean = pinch * pinch * (3 - 2 * pinch) * GENIE_BEND;
  const w = GLYPH_WIN, i = GLYPH_DOCK, left = [], right = [];
  for (let k = 0; k <= GLYPH_ROWS; k++) {
    const v = k / GLYPH_ROWS;
    const t = genieTravel(v, p);
    const y = w.top + v * w.height + (i.top + v * i.height - (w.top + v * w.height)) * t;
    const f = Math.max(t, lean * v * v * (3 - 2 * v));
    left.push(`${+(w.left + (i.left - w.left) * f).toFixed(2)} ${+y.toFixed(2)}`);
    right.push(`${+(w.left + w.width + (i.left + i.width - w.left - w.width) * f).toFixed(2)} ${+y.toFixed(2)}`);
  }
  const pts = [...left, ...right.reverse()];
  return `M${pts[0]} ${pts.slice(1).map((q) => `L${q}`).join(' ')} Z`;
};
// The hover's keyframes, evenly spaced in time: the flight's OutSine from the dock to the rest pour.
export const GENIE_GLYPH_STEPS = 12;
export const genieGlyphKeyframes = () => Array.from({ length: GENIE_GLYPH_STEPS + 1 }, (_, k) => {
  const t = k / GENIE_GLYPH_STEPS;
  return { at: Math.round(t * 100), d: genieGlyphPath(1 - (1 - GENIE_GLYPH_REST_P) * Math.sin((t * Math.PI) / 2)) };
});

export const MOTION_ICONS = Object.freeze({
  none: svg('none',
    '<circle cx="8" cy="8" r="5.6"/>' +
    `<line class="mm-line" x1="12.05" y1="3.95" x2="3.95" y2="12.05" stroke-dasharray="${NONE_LINE_LEN}"/>`),
  slide: svg('slide',
    `<path class="mm-genie" d="${genieGlyphPath(GENIE_GLYPH_REST_P)}"/>` +
    '<path class="mm-dock" d="M8.2 14.4 H14.2"/>'),
  neon: svg('neon',
    '<rect class="mm-frame" x="6" y="2.5" width="7.5" height="7.5" rx="1.6" pathLength="1" stroke-dasharray="1"/>' +
    '<path class="mm-beam" d="M2.5 13.5 L6 10" pathLength="1" stroke-dasharray="1"/>' +
    '<path class="mm-beam" d="M2.5 13.5 L13.5 10" pathLength="1" stroke-dasharray="1" stroke-width="1"/>' +
    '<path class="mm-beam" d="M2.5 13.5 L6 2.5" pathLength="1" stroke-dasharray="1" stroke-width="1"/>'),
  transition: svg('transition',
    `<path class="mm-shaft" d="M4.5 11.5 L11.5 4.5" stroke-dasharray="${TRANSITION_SHAFT_LEN}"/>` +
    '<path class="mm-head" d="M6.5 4.5 H11.5 V9.5"/>'),
  water: svg('water',
    '<path class="mm-drop" fill="currentColor" stroke="none" ' +
    'd="M8 2.4 C8 2.4 3.9 7.4 3.9 10.1 A4.1 4.1 0 0 0 12.1 10.1 C12.1 7.4 8 2.4 8 2.4 Z"/>'),
  fire: svg('fire',
    '<path class="mm-flame" fill="currentColor" stroke="none" ' +
    'd="M8.2 1.6 C9.4 4.2 12.3 5.8 12.3 9.3 A4.3 4.3 0 0 1 3.7 9.3 C3.7 7.4 5 6.4 5.6 4.9 ' +
    'C6.4 6 6.9 6.7 7.4 6.5 C7 5 7.5 3.2 8.2 1.6 Z"/>'),
  particles: svg('particles',
    '<g fill="currentColor" stroke="none">' +
    '<circle class="mm-mote" cx="4" cy="6" r="1.3"/><circle class="mm-mote" cx="8.5" cy="4.2" r="1"/>' +
    '<circle class="mm-mote" cx="12" cy="7" r="1.2"/><circle class="mm-mote" cx="6.2" cy="10.5" r="1.1"/>' +
    '<circle class="mm-mote" cx="10.4" cy="11.6" r="1.35"/></g>'),
});

// The icon for a mode, or '' for a value that has none (a stale stored key).
export const motionModeIcon = (mode) => MOTION_ICONS[mode] || '';
