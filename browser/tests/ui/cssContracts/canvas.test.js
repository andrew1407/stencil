// CSS contracts (tests/helpers/cssContract.js): the declarations a re-pin of tests/pins/css.json may never drop, as rows
// over the same file-blind inventory, one test per area. The canvas's own scroll bars, its foot and the incognito beam.
import { cssContractTests } from '../../helpers/cssContract.js';

const THUMB = '.canvas-sb-thumb';

cssContractTests({
  // js/ui/canvas/scrollbars.js draws the canvas's bars; every other panel keeps the native thin bar
  // (tests/ui/canvas/canvas-scrollbar.test.js).
  'canvas scroll bars: native off on the canvas, own bars accent only on the hovered one': [
    { why: 'native bars off (standard)', sel: '.canvas-viewport', has: { overflow: 'auto', 'scrollbar-width': 'none' } },
    { why: 'native bars off (webkit)', sel: '.canvas-viewport::-webkit-scrollbar', has: { display: 'none', width: '0', height: '0' } },
    { why: 'no native colouring left on the canvas', match: /\.canvas-viewport[:.]/, lacks: ['scrollbar-color'] },
    { why: 'per-bar hover: the vertical rule keys on the vertical bar\'s own :hover',
      sel: `.canvas-sb-y:hover ${THUMB}, .canvas-sb-y.canvas-sb-drag ${THUMB}`,
      has: { width: '9px', right: '1.5px', background: 'var(--sb-thumb-hover)' } },
    { why: 'and the horizontal on its own', sel: `.canvas-sb-x:hover ${THUMB}, .canvas-sb-x.canvas-sb-drag ${THUMB}`,
      has: { height: '9px', bottom: '1.5px', background: 'var(--sb-thumb-hover)' } },
    { why: 'thin (6px) pills at rest; only the swell across a bar eases', sel: `.canvas-sb-y ${THUMB}`,
      has: { width: '6px', right: '3px', transition: 'background-color 0.15s, width 0.15s, right 0.15s' } },
    { why: 'an eased length beside a jumping offset ran the thumb past its bar on a fast zoom', sel: `.canvas-sb-x ${THUMB}`,
      has: { height: '6px', bottom: '3px', transition: 'background-color 0.15s, height 0.15s, bottom 0.15s' } },
    { why: 'the shared thumb rule eases no length, and the thumb is grey', sel: THUMB,
      has: { position: 'absolute', background: 'var(--sb-thumb)', 'border-radius': '999px' }, lacks: [['transition', /\b(width|height)\b/]] },
    { why: 'faded bars let the pointer through (desktop WA_TransparentForMouseEvents parity)', sel: '.canvas-sb.canvas-sb-on',
      has: { opacity: '1', 'pointer-events': 'auto' } },
    { why: 'hover IS the accent, light theme', sel: ':root', has: { '--sb-thumb-hover': 'var(--accent)' } },
    { why: 'hover IS the accent, dark theme', sel: '[data-theme="dark"]', has: { '--sb-thumb-hover': 'var(--accent)' } },
    { why: 'app-wide: every scrollable gets the thin grey bar', sel: '*',
      has: { 'scrollbar-width': 'thin', 'scrollbar-color': 'var(--sb-thumb) transparent' } },
    { why: 'and the accent only via .sb-hover', sel: '.sb-hover', has: { 'scrollbar-color': 'var(--sb-thumb-hover) transparent' } },
  ],
  // The slot under the canvas (tests/ui/canvas/canvasFoot.test.js).
  'canvas foot: the hint and the read-out share one cell': [
    { why: 'the hint and the read-out share one grid cell', sel: '.canvas-foot > :is(.coord-status, .drop-hint)',
      has: { 'grid-area': '1 / 1' } },
    { why: 'the read-out folds while the hint is in use', sel: 'body.canvas-empty .coord-status', has: { opacity: '0', 'max-height': '0' } },
    { why: 'the key combination wraps whole', sel: '.drop-hint-keys', has: { 'white-space': 'nowrap' } },
  ],
  // The Neon beam over the incognito frame (tests/ui/canvas/incognitoBeam.test.js).
  'incognito beam: one pattern, the frame\'s own': [
    { why: 'no second pattern is laid over the frame', match: /^\|body\.ig-beam /, min: 4,
      lacks: [/background|dash|outline-(width|style)/], values: /dash/ },
    { why: 'the top and bottom parts span the whole edge', sel: 'body.ig-beam .ig-t, body.ig-beam .ig-b', has: { width: '100%' } },
  ],
});
