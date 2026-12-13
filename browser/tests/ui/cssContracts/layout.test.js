// CSS contracts (tests/helpers/cssContract.js): the declarations a re-pin of tests/pins/css.json may never drop, as rows
// over the same file-blind inventory, one test per area. The canvas frame, the coordinate rows and the Draw toggle.
import { cssContractTests } from '../../helpers/cssContract.js';
import { anchorSquare } from '../../../js/ui/pageFit/icons.js';
import { PAGE_ANCHORS } from '../../../js/core/parse/pageFit.js';

const CENTRING_TRAPS = ['justify-content', 'align-items', 'place-content', 'text-align'];
const PF_PLAY = (part) => `.accent-dd-opt:hover ${part}, .accent-dd-trigger:hover ${part}, .mm-play${part}`;
const SWING = (l, r) => [
  { at: '@keyframes ' + l, sel: '0%, 100%', has: { transform: 'none' } },
  { at: '@keyframes ' + l, sel: r[0], has: { transform: 'translateX(-1.2px)' } },
  { at: '@keyframes ' + l, sel: r[1], has: { transform: 'translateX(1.2px)' } },
];
const ACCENT_WASH = 'color-mix(in srgb, var(--accent) 18%, transparent)';

cssContractTests({
  // The canvas is CENTRED in its viewport whenever the picture is smaller than the frame, by auto margins:
  // `text-align` / `justify-content: center` centre an OVERFLOWING child too and put its top-left corner out of
  // scroll range for good (the zoom math, js/core/zoom/pan.js canvasOrigin, follows the margins).
  'canvas centring: a flex-column viewport, an auto-margin canvas, no centring keywords': [
    { why: 'a row would lay the incognito frame BESIDE the canvas instead of over the viewport', sel: '.canvas-viewport',
      has: { display: 'flex', 'flex-direction': 'column' } },
    { why: 'the frame fills its column up to the syncViewportHeight cap, and a tall canvas still scrolls inside it',
      sel: '.canvas-viewport', has: { flex: '1 1 auto', 'min-height': '0' },
      lacks: [[/height/, /^(auto|fit-content|max-content)\b/], ...CENTRING_TRAPS] },
    { why: 'auto margins centre it; a shrinkable flex item would squash the picture; it shrink-wraps the canvas',
      sel: '.canvas-container', has: { margin: 'auto', flex: 'none' }, lacks: [/width/, ...CENTRING_TRAPS] },
    { why: 'fullscreen centres through the shared auto margins, not keywords that made the frame a second row item',
      sel: 'body.fullscreen-mode .canvas-viewport', has: { display: 'flex' }, lacks: ['justify-content', 'align-items'] },
    { why: 'an overflowing canvas would otherwise shrink the incognito frame off the viewport it traces',
      sel: '.incognito-frame', has: { flex: 'none' } },
  ],
  // The Points and Lines rows against the desktop's SelectionPanel: a hovered row takes the accent at 45/255
  // (rowWash), the lone message row the neutral grey; a cell a double-click edits shows the I-beam.
  'coordinate rows: the desktop\'s hover wash, and the I-beam on the cells a double-click edits': [
    { why: 'a hovered Points row takes the accent wash, and keeps the hand', sel: '.coordinates-table tbody tr:hover',
      has: { 'background-color': ACCENT_WASH, cursor: 'pointer' } },
    { why: 'a hovered Lines row takes the same wash', sel: '.lines-row:hover', has: { 'background-color': ACCENT_WASH } },
    { why: 'the lone message row hovers grey', sel: '.coordinates-table tbody tr:has(.empty-message):hover',
      has: { 'background-color': 'var(--bg-coord-hover)' } },
    { why: 'the pixel cells edit on a double-click', sel: '.coordinates-table td:is(.cell-px-x, .cell-px-y)', has: { cursor: 'text' } },
    { why: 'the line number edits on a double-click', sel: '.lines-num', has: { cursor: 'text' } },
    { why: 'the rest of a Lines row keeps the hand', sel: '.lines-row', has: { cursor: 'pointer' } },
    { why: 'under the webcore skin a hovered row is the light face; a selected one keeps the navy bar',
      match: /^\|:root\[data-skin="webcore"\] :is\(\.coordinates-table tbody tr\.row-highlighted(?=.*\.coordinates-table tbody tr:hover:not\(\.row-focused\):not\(\.lines-row-selected\))(?=.*\.lines-row:hover:not\(\.lines-row-selected\))/,
      has: { background: 'var(--wc-light) !important' } },
  ],
  // The Draw group's Start/Stop is an accent toggle, not the global green `button.active`; its width is pinned by
  // measurement (js/ui/motion.js pinWidestFace), so the stylesheet guesses none and the swap's ghost moves nothing.
  'draw toggle: accent-filled when running, never green, gated on :not(:disabled), and a swap that keeps its box': [
    { why: 'green must not reach the draw toggle, nor a hard-coded colour: the accent is the user\'s to change', min: 4,
      match: /^\|#draw-toggle/, values: /--success|#(?!fff\b)[0-9a-f]{3,6}\b/i },
    { why: 'every accent paint is gated on :not(:disabled), so a disabled toggle falls through to button:disabled',
      match: /^\|#draw-toggle(?!.*:not\(:disabled\))/, values: /var\(--accent\)/, lacks: [['background', /^transparent$/]] },
    { why: 'idle: the plain UI outline and the theme\'s own ink, reading as text', sel: '#draw-toggle:not(:disabled)',
      has: { background: 'transparent', 'border-color': 'var(--ui-outline)', color: 'var(--text-main)' } },
    { why: 'drawing: accent-FILLED, in the ink the accent picked for itself', sel: '#draw-toggle.active:not(:disabled)',
      has: { background: 'var(--accent)', color: 'var(--on-accent)' } },
    { why: 'the global active rule keeps its fixed green ground, so white whatever the accent', sel: 'button.active',
      has: { background: 'var(--success)', color: '#fff' } },
    { why: 'every filled variant is named, or a fill out-specifies :disabled and reads as clickable',
      match: /^\|(?=.*\bbutton\.active:disabled\b)(?=.*\bbutton\.primary:disabled\b)/, has: { background: 'var(--disabled-bg)' } },
    { why: 'the border is always there (transparent when off), so no state changes the box', sel: '#draw-toggle',
      has: { border: '1px solid transparent' } },
    { why: 'border-box: the 1px outline is inside the pinned width', sel: '*', has: { 'box-sizing': 'border-box' } },
    { why: 'no hard-coded width (a magic number fits one font and one language): the floor is the content, centred',
      sel: '.btn-draw-fixed', has: { 'min-width': 'max-content', 'justify-content': 'center' },
      lacks: [['width', /^[\d.]+(rem|px|em|ch)/]] },
    { why: 'the outgoing face is stacked ON the new one, out of flow, and never swallows a click', sel: '.swap-ghost',
      has: { position: 'absolute', inset: '0', 'pointer-events': 'none' } },
    { why: 'the host is the ghost\'s containing block', sel: '.swapping', has: { position: 'relative' } },
    { why: 'the glyph turns in', at: '@keyframes swapGlyphIn', sel: 'from', has: { opacity: '0', transform: /^rotate\(-115deg\)/ } },
    { why: 'the word rises', at: '@keyframes swapLabelIn', sel: 'from', has: { opacity: '0', transform: /^translateY\(/ } },
    { why: 'the ghost is excluded from the entering animation', sel: '.swapping > span:not(.swap-ghost)' },
    { why: 'the swap never touches the pinned width', match: /^\|[^|]*\.swapping/, lacks: [/width/] },
    { why: 'reduced motion leaves the new face and no motion', at: '@media (prefers-reduced-motion: reduce)',
      sel: '.swapping > svg, .swapping > span:not(.swap-ghost)', has: { animation: 'none' } },
    { why: 'and no ghost, right after it', at: '@media (prefers-reduced-motion: reduce)', sel: '.swap-ghost',
      has: { display: 'none', animation: 'none' }, after: '.swapping > svg, .swapping > span:not(.swap-ghost)' },
  ],
  // A stale hover is held off (js/ui/bindings/pointer/hoverResync.js, tests/ui/bindings/pointer/hoverResync.test.js).
  'pointer: a held-off hover': [
    { why: 'held off, no element takes the pointer, so none reads :hover', sel: 'body.hover-stale *',
      has: { 'pointer-events': 'none !important' } },
  ],
  // The page-fit glyphs play on hover, from the trigger and once on a change (css/animations/pageFit.css,
  // tests/ui/pageFit/pageFitIcons.test.js).
  'page-fit icons: each glyph plays on hover': [
    { why: 'the shaft draws on hover', sel: PF_PLAY(' .pf-shaft'), has: { animation: /./ } },
    { why: 'the head draws on hover', sel: PF_PLAY(' .pf-head'), has: { animation: /./ } },
    { why: 'one dash after another, 2.25× the first pace', sel: PF_PLAY(' .pf-dash'),
      has: { animation: /^pfDash 0\.031s linear calc\(var\(--i\) \* 0\.03s\) both/ } },
    { why: 'each dash draws itself', at: '@keyframes pfDash', sel: 'from', has: { 'stroke-dashoffset': '1' } },
    { why: 'each dash draws itself', at: '@keyframes pfDash', sel: 'to', has: { 'stroke-dashoffset': '0' } },
    { why: 'out of the centre', at: '@keyframes pfShaft', sel: 'from', has: { 'stroke-dashoffset': '3.6' } },
    { why: 'out of the centre', at: '@keyframes pfShaft', sel: 'to', has: { 'stroke-dashoffset': '0' } },
    ...SWING('pfShake', ['16.7%, 50%, 83.3%', '33.3%, 66.7%']).map((r) => ({ why: 'left and right, three times', ...r })),
    { why: 'the centre anchor shakes 1.5× slower than place', sel: PF_PLAY('.pf-a-center .pf-inner'),
      has: { animation: /^pfSettle 0\.9s/ } },
    ...SWING('pfSettle', ['8.7%, 29.3%, 59.2%', '18.4%, 42.3%']).map((r) => ({ why: '…its swings slowing toward the end', ...r })),
    { why: 'the toolbar face: 1.3×', sel: '.accent-dd-trigger .pf-icon', has: { width: '21px', height: '21px' } },
    { why: 'the other anchors travel 1.5× slower than the 0.45s fit', sel: PF_PLAY('.pf-anchor:not(.pf-a-center) .pf-inner'),
      has: { animation: /^pfAnchor 0\.675s/ } },
    { why: 'menu rows: larger, thinner', sel: '.accent-dd-opt .pf-icon', has: { width: '20px', height: '20px', 'stroke-width': '1.2' } },
    { why: 'each anchor flies in from the centre', at: '@keyframes pfAnchor', sel: 'from',
      has: { transform: 'translate(var(--pf-dx), var(--pf-dy))' } },
    { why: 'to its own square', at: '@keyframes pfAnchor', sel: 'to', has: { transform: 'none' } },
    ...PAGE_ANCHORS.filter((a) => a !== 'center').map((a) => ({ why: `${a} starts at the centre square: its offset is centre − anchor`,
      sel: `.pf-a-${a}`, has: { '--pf-dx': `${5.5 - anchorSquare(a).x}px`, '--pf-dy': `${5.5 - anchorSquare(a).y}px` } })),
    { why: 'reduced motion plays none of it', at: '@media (prefers-reduced-motion: reduce)', sel: '.pf-icon *',
      has: { animation: 'none !important' } },
  ],
});
