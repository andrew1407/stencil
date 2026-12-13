// CSS contracts (tests/helpers/cssContract.js): the declarations a re-pin of tests/pins/css.json may never drop, as rows
// over the same file-blind inventory, one test per area. The canvas overlays, fullscreen ground, the panel width,
// the project rows, the blank-image card, the console window and the vice checkbox.
import { cssContractTests } from '../../helpers/cssContract.js';

cssContractTests({
  // The empty-editor "＋ Blank image" card owns only its own box: the overlay stretches across the whole empty canvas
  // (inset: 0) as LAYOUT, not a hit target — without pointer-events:none the whole void is clickable and wears the
  // card's cursor.
  'canvas overlays: the blank-image card and the incognito frame never eat the pointer': [
    { why: 'the stretched overlay must not take clicks', sel: '.idle-create', has: { inset: '0', 'pointer-events': 'none' } },
    { why: 'only the card itself does, and it reads as the control it is', sel: '.idle-create-btn',
      has: { 'pointer-events': 'auto', cursor: 'pointer' } },
    { why: 'the incognito frame is pointer-transparent', sel: '.incognito-frame', has: { 'pointer-events': 'none' } },
    { why: 'pointer-events inherits: the edges inherit the frame\'s transparency, never re-enable it', sel: '.ig-edge',
      lacks: ['pointer-events'] },
    { why: 'the idle card steps whole → compact', at: '@container (max-width: 176px) or (max-height: 125px)',
      sel: '.idle-create .idle-create-btn', has: { padding: '6px 14px', gap: '0' } },
    { why: 'the compact card drops its icon', at: '@container (max-width: 176px) or (max-height: 125px)',
      sel: '.idle-create .idle-create-icon', has: { display: 'none' } },
    { why: '…then hides', at: '@container (max-width: 140px) or (max-height: 52px)', sel: '.idle-create .idle-create-btn',
      has: { visibility: 'hidden' } },
    { why: 'the empty canvas wears no rim', sel: ':root body.canvas-empty .canvas-container', has: { 'box-shadow': 'none' } },
  ],
  // Fullscreen keeps the themed page ground and no frame, image or not (desktop [fsView]).
  'fullscreen: the themed ground, no frame, no black': [
    { why: 'fullscreen keeps the themed page ground', sel: 'body.fullscreen-mode .canvas-viewport',
      has: { background: /^var\(--bg-page\)/ } },
    { why: 'below the system\'s menu-bar band a hairline and its corners showed (user report)',
      sel: 'body.fullscreen-mode .canvas-viewport',
      has: { border: '0 !important', 'border-radius': '0 !important', 'box-shadow': 'none !important' } },
    { why: 'the leave-flight shrinks out of that same ground: the one a skin dressed it in, else the page\'s',
      sel: 'body:not(.fullscreen-mode) .canvas-viewport.flip-active', has: { background: 'var(--fs-ground, var(--bg-page))' } },
    { why: 'no black ground is left anywhere in fullscreen', match: /fullscreen-mode/, values: /#000\b/ },
  ],
  // The untouched panel width is one token, and every fallback reads it; the container shrinks with the window.
  'panel width and container: one token, no content sizing': [
    { why: '--coord-panel-default sits inside the clamp range', sel: ':root',
      cmp: { prop: '--coord-panel-default', op: '>=', value: 240 } },
    { why: '--coord-panel-default sits inside the clamp range', sel: ':root',
      cmp: { prop: '--coord-panel-default', op: '<=', value: 640 } },
    { why: 'a hard-coded fallback beside the token is how the two drifted apart', match: /./,
      values: /var\(--coord-panel-width,\s*\d/ },
    { why: '.container must not size to its content: an auto cross-axis margin turns OFF flex stretch, which let '
      + 'this box size to its content and grow past the window; and it must be allowed to shrink', sel: '.container',
      has: { 'min-width': '0' }, lacks: [['margin', /^0\s+auto/]] },
  ],
  // The project row: keyboard focus is visible, the hold stays the reorder pickup with no press state of ours, and the
  // hover preview is a GLANCE, not a lightbox.
  'project rows: the focus ring, no press state, a glance-sized preview': [
    { why: 'keyboard focus is visible', sel: '.project-row:focus-visible', has: { outline: /./ } },
    { why: 'no press state of ours — the drag ghost is the hold feedback', match: /\.project-row\.project-holding/,
      min: 0, absent: true },
    { why: 'the list still scrolls by finger', sel: '.connect-row, .project-row', has: { 'touch-action': 'pan-y' } },
    { why: 'the drag pickup keeps its own dim state', sel: '.project-row.project-dragging', has: { opacity: /./ } },
    { why: 'capped to a quarter of the viewport width and a fifth of its height, with width: auto so the height cap '
      + 'binds on tall thumbnails', sel: '.project-thumb-zoom img',
      has: { 'max-width': '25vw', 'max-height': '20vh', width: 'auto' } },
  ],
  // The console window keeps the overlay transparent and pointer-free under every backdrop setting.
  'console window: transparent, pointer-free, and out of the touch scroll lock': [
    { why: 'the overlay stays transparent and pointer-free under every backdrop setting',
      sel: '#console-overlay, :root[data-modal-backdrop] #console-overlay.modal-open, '
        + ':root[data-modal-backdrop] #console-overlay.modal-closing',
      has: { background: 'transparent', 'pointer-events': 'none' } },
    { why: 'the window itself takes the pointer', sel: '#console-overlay .app-modal', has: { 'pointer-events': 'auto' } },
    { why: 'the console never blurs what is behind it', match: /#console-overlay/, lacks: [['backdrop-filter', /blur/]] },
    { why: 'the page under an open console still scrolls: the lock that holds the page still leaves it out',
      at: '@media (hover: none) and (pointer: coarse)',
      sel: ':root[data-modal-backdrop]:has(:is(.app-modal-overlay, #settings-modal-overlay).modal-open:not(.modal-popover, #console-overlay))',
      has: { overflow: 'hidden' } },
  ],
  // css/vice/tiles.css: a hovered box only rings its rim (user report: a ticked box went plain pink under the pointer).
  'vice checkbox: a hovered box only rings its rim': [
    { why: 'the checkbox hover rule exists, and rings the rim',
      sel: ':root[data-skin="vice"] :is(input[type="checkbox"]:hover:not(:disabled), label:hover > input[type="checkbox"]:not(:disabled))',
      has: { outline: /./ } },
  ],
});
