// The destiny emblems of the drawing tools, as part lists lib/destiny/rules.js paints in silver.
// Chevrons, blades, ticks, the cross, crop brackets, turns and the shape handles; each hook its own class.
// Browser twin: js/ui/destiny/runes/editing.js, the whole file (tests/portParity.test.js).
import { blade, bar, diamond, vee, arc, arcArrow, arrowHead, plate, frame, poly, mirror } from './shapes.js';

const part = (s, more = {}) => ({ s, ...more });
const all = (...lists) => lists.flat();

// A quill on one curved shaft (a quadratic from its nib, down in the bottle's mouth, bending to its tip at the top
// right): a bare stem, then the vane hung mostly below the shaft, tapering to the tip, a tuft of down at its foot.
const Q0 = [5.8, 15.6], Q1 = [8.2, 6.2], Q2 = [22.6, 1.6], VANE = 0.28;
const quillAt = (t, off = 0) => {
  const u = 1 - t, x = u * u * Q0[0] + 2 * u * t * Q1[0] + t * t * Q2[0], y = u * u * Q0[1] + 2 * u * t * Q1[1] + t * t * Q2[1];
  const dx = 2 * u * (Q1[0] - Q0[0]) + 2 * t * (Q2[0] - Q1[0]), dy = 2 * u * (Q1[1] - Q0[1]) + 2 * t * (Q2[1] - Q1[1]);
  const L = Math.hypot(dx, dy);
  return [x + (-dy / L) * off, y + (dx / L) * off];
};
const vaneWidth = (t) => Math.sin(Math.PI * ((t - VANE) / (1 - VANE)) ** 0.75);
const along = (t0, t1, n = 14) => Array.from({ length: n + 1 }, (_, i) => t0 + ((t1 - t0) * i) / n);
const quillVane = () => poly(...along(VANE, 1).map((t) => quillAt(t, 4.6 * vaneWidth(t))),
  ...along(VANE, 1).reverse().slice(1, -1).map((t) => quillAt(t, -1.9 * vaneWidth(t))));
const quillStem = () => along(0, VANE + 0.05, 6).slice(1).flatMap((t, i, ts) => blade(quillAt(i ? ts[i - 1] : 0), quillAt(t), 1.4, 0, 0));
const quillDown = () => [[0.31, -2, 0.28], [0.34, -1.8, 0.37], [0.33, 2.2, 0.3]].flatMap(([t, off, t2]) =>
  blade(quillAt(t), quillAt(t2, off), 0.9, 0, 0.5));
const quillCuts = () => [...along(VANE, 0.97, 8).slice(1).map((t, i, ts) => [quillAt(i ? ts[i - 1] : VANE), quillAt(t)]),
  [quillAt(0.56, 4.6 * vaneWidth(0.56)), quillAt(0.48, 1.4)], [quillAt(0.78, 4.6 * vaneWidth(0.78)), quillAt(0.71, 1.2)]];

const chevronUp = [part(all(vee([5, 15.5], [12, 8.5], [19, 15.5], 3.2), diamond(12, 19, 1.6)))];
const turn = (parts, f) => parts.map((p) => ({ ...p, s: p.s.map(({ p: pts, hole }) => ({ p: pts.map(f), hole })) }));
const down = ([x, y]) => [x, 24 - y], right = ([x, y]) => [24 - y, x], left = ([x, y]) => [y, x];

const line = [
  part(blade([4.5, 19.5], [19.5, 4.5], 2.4, 0.15, 0.15), { cls: 'ic-stroke' }),
  part(diamond(4.5, 19.5, 3.1), { cls: 'ic-handle' }),
  part(diamond(19.5, 4.5, 3.1), { cls: 'ic-handle' }),
];
const rect = [
  part(frame(4.5, 4.5, 15, 15, 2.1, 2.2), { cls: 'ic-box' }),
  part(diamond(4.5, 19.5, 3.1), { cls: 'ic-handle' }),
  part(diamond(19.5, 4.5, 3.1), { cls: 'ic-handle' }),
];
const undo = [
  part(arrowHead([2, 9], 180, 6.5, 8.5), { cls: 'ic-head' }),
  part(all(bar([6.5, 9], [15, 9], 2.8), arc(15, 14, 5, 2.8, -90, 90), blade([15, 19], [9, 19], 2.8, 0, 0.45)), { cls: 'ic-shaft' }),
];
const plusBlades = (cx, cy, r, w) => [
  part(blade([cx, cy - r], [cx, cy + r], w, 0.16, 0.16), { cls: 'ic-stroke' }),
  part(blade([cx - r, cy], [cx + r, cy], w, 0.16, 0.16), { cls: 'ic-stroke' }),
];
const dots = (classes) => classes.map((cls, i) => part(diamond(5 + 7 * i, 12, 2.3), cls ? { cls } : {}));

export const EDITING_RUNES = Object.freeze({
  'chevron-up': chevronUp,
  'chevron-down': turn(chevronUp, down),
  'chevron-right': turn(chevronUp, right),
  'chevron-left': turn(chevronUp, left),
  pencil: [
    part(all(quillVane(), quillStem(), quillDown()), { k: quillCuts() }),
    part(all(plate(1.6, 16.8, 8.4, 6.4, 1.4), plate(3.2, 14.6, 5.2, 2.4, 0.5)),
      { i: plate(2.5, 18.8, 6.6, 3.6, 0.8), k: [[[3.6, 15.3], [8, 15.3]]] }),
  ],
  check: [part(all(blade([3, 12], [9, 18], 3.4, 0.35, 0), blade([9, 18], [21, 5], 3.6, 0, 0.35), diamond(9, 17.4, 2.3)), { cls: 'ic-tick' })],
  x: [   // the line-art's order: the slash first, then the backslash (icons.json x)
    part(blade([19.5, 4.5], [4.5, 19.5], 3.2, 0.16, 0.16), { cls: 'ic-stroke' }),
    part(blade([4.5, 4.5], [19.5, 19.5], 3.2, 0.16, 0.16), { cls: 'ic-stroke' }),
  ],
  crop: [
    part(all(blade([6, 1], [6, 18], 2.6, 0.25, 0), blade([6, 18], [23, 18], 2.6, 0, 0.25), diamond(6, 18, 1.9)), { cls: 'ic-crop-bl' }),
    part(all(blade([1, 6], [18, 6], 2.6, 0.25, 0), blade([18, 6], [18, 23], 2.6, 0, 0.25), diamond(18, 6, 1.9)), { cls: 'ic-crop-tr' }),
  ],
  'rotate-ccw': [part(arcArrow(12, 12.5, 8, 2.8, 160, -130, 6, 7.5))],
  'rotate-cw': [part(arcArrow(12, 12.5, 8, 2.8, 20, 310, 6, 7.5))],
  'flip-horizontal': [
    part(poly([2.5, 6], [9.5, 12], [2.5, 18], [4.4, 12]), { cls: 'ic-half-l' }),
    part(poly([21.5, 6], [14.5, 12], [21.5, 18], [19.6, 12]), { cls: 'ic-half-r' }),
    part(all(...[3, 9, 15, 21].map((y) => diamond(12, y, 1, 1.9)))),
  ],
  play: [part(poly([5.5, 3], [21, 12], [5.5, 21], [8.5, 12]), { k: [[[8.5, 12], [17.5, 12]]] })],
  stop: [part(plate(5, 5, 14, 14, 3.5), { i: diamond(12, 12, 2.6) })],
  pause: [part(plate(5.5, 4.5, 5, 15, 1.6)), part(plate(13.5, 4.5, 5, 15, 1.6))],
  line,
  rect,
  'rect-filled': [part(plate(3.5, 6, 17, 12, 3), { i: diamond(12, 12, 2.4) })],
  eraser: [
    part(bar([5, 18.5], [17.5, 6], 8.6), { cls: 'ic-body', k: [[[6, 11.3], [12.3, 17.6]]] }),
    part(blade([7, 21.6], [22.5, 21.6], 1.7, 0.1, 0.35), { cls: 'ic-baseline' }),
  ],
  undo,
  redo: mirror(undo),
  dots: dots(['ic-dot', 'ic-dot', 'ic-dot']),
  more: dots(['ic-dot-l', null, 'ic-dot-r']),
  plus: plusBlades(12, 12, 8.5, 3.4),
  minus: [part(blade([3.5, 12], [20.5, 12], 3.2, 0.12, 0.12))],
  'plus-circle': [part(all(arc(12, 12, 9.2, 2, 0, 360))), ...plusBlades(12, 12, 5, 2.4)],
  swap: [
    part(all(blade([2.5, 6], [16.5, 6], 2.6, 0.2, 0), arrowHead([22, 6], 0, 6.5, 7.5)), { cls: 'ic-arrow-top' }),
    part(all(blade([21.5, 18], [7.5, 18], 2.6, 0.2, 0), arrowHead([2, 18], 180, 6.5, 7.5)), { cls: 'ic-arrow-bot' }),
  ],
  compare: [
    part(frame(3, 3, 18, 18, 2.1, 2.5), { cls: 'ic-box' }),
    part(blade([19.5, 4.5], [4.5, 19.5], 2.3, 0.15, 0.15), { cls: 'ic-stroke' }),
  ],
  'draw-mode-line': line,
  'draw-mode-rect': rect,
});
