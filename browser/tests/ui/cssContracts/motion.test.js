// CSS contracts (tests/helpers/cssContract.js): the declarations a re-pin of tests/pins/css.json may never drop, as rows
// over the same file-blind inventory, one test per area. The motion half of animations.css: the canvas flight and its
// landings, the transcript reveal, the icon trigger, the filter entrance, the folds, the view transition and the dust.
import { cssContractTests } from '../../helpers/cssContract.js';

const REDUCED = '@media (prefers-reduced-motion: reduce)';
const ICON_PARTS = ':is(.ic, .draw-mode-icon, .ic *, .draw-mode-icon *)';
const esc = (s) => s.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');

cssContractTests({
  // The FLIP flight (js/ui/motion.js) and the canvas landings a drop plays.
  'canvas flight and landing: no mid-flight scrollbars, lifted, a glow-only arrival': [
    { why: 'scrollbars belong to the settled state — appearing/disappearing mid-scale IS the flicker',
      sel: '.canvas-viewport.flip-active', has: { overflow: 'hidden !important' } },
    { why: 'LEAVING starts scaled far beyond the in-flow box: the shrinking viewport is lifted above the restored page chrome',
      sel: 'body:not(.fullscreen-mode) .canvas-viewport.flip-active', has: { position: 'relative', 'z-index': /^100\d\d$/ } },
    { why: 'the arriving canvas glows only: canvasLand animates transform too and would win over the FLIP, snapping '
      + 'the flight away', sel: '.canvas-container.drop-arriving', has: { animation: /canvasLandGlow/ },
      lacks: [['animation', /canvasLand /]] },
    { why: 'the shrunken start must paint above the page it grows out of', sel: '.canvas-container.arrive-active',
      has: { 'z-index': /./ } },
    { why: 'the closing overlay cannot swallow the drop it is dismissing for, and leaves on an animation',
      sel: '#global-drop-overlay.drop-closing', has: { 'pointer-events': 'none', animation: /dropOverlayOut/ } },
    { why: 'the canvas reveals on a drop', sel: '.canvas-container.drop-landing', has: { animation: /^canvasLand / } },
    { why: 'reduced motion drops #global-drop-overlay.drop-closing, .canvas-container.drop-landing and .drop-arriving',
      at: REDUCED, sel: '#global-drop-overlay.drop-closing, .canvas-container.canvas-rise, .canvas-container.drop-arriving, '
        + '.canvas-container.drop-landing, .canvas-sink', has: { animation: 'none' } },
    // Both layers: the picture and the lines stacked over it hide and return together.
    { why: 'hidden while the dust falls', sel: '.canvas-viewport.canvas-clearing #canvas, .canvas-viewport.canvas-clearing '
      + '#canvas-overlay, .canvas-viewport.canvas-clearing .idle-create, .canvas-viewport.canvas-holding .idle-create',
      has: { opacity: '0' } },
    { why: 'and while the dust gathers — or the finished picture sits behind its own motes; the hide is instant',
      sel: '.canvas-viewport.canvas-assembling #canvas, .canvas-viewport.canvas-assembling #canvas-overlay',
      has: { opacity: '0', transition: 'none' } },
    { why: 'the fade back up is still a transition',
      sel: '.canvas-viewport .idle-create, .canvas-viewport #canvas, .canvas-viewport #canvas-overlay',
      has: { transition: /^opacity/ } },
  ],
  // Scrolling is continuous, so the reveal is a one-element mask dissolve, never a clone per particle; the mask is
  // mounted only on rows straddling an edge (four gradient layers on every row made a long transcript stutter).
  'transcript reveal: a registered dissolve, a mask only at the edge, whole under reduced motion': [
    { why: 'a settled row composites no mask at all', sel: '.reveal-item', lacks: [/mask-image/] },
    { why: 'out-of-view rows rest fully dissolved, and a readable row is never displaced', sel: '.reveal-item',
      has: { '--dissolve': '1', transform: 'none' } },
    { why: 'the dissolve is a transition, not a jump', sel: '.reveal-item', has: { transition: /^--dissolve/ } },
    { why: '--dissolve must be REGISTERED or it cannot be transitioned — it would jump', sel: '@property --dissolve',
      has: { syntax: '"<number>"' } },
    { why: 'the wipe is anchored to the visible span, not to the row', sel: '.reveal-item.reveal-masked',
      has: { 'mask-image': /^(?=.*var\(--vis-start)(?=.*var\(--vis-end)/ } },
    { why: 'the grain and the wipe are UNIONed: intersect would punch dot-holes through a settled row',
      sel: '.reveal-item.reveal-masked', has: { 'mask-composite': 'add' } },
    { why: 'a tiled dot grain', sel: '.reveal-item.reveal-masked', has: { 'mask-image': /radial-gradient/ } },
    { why: 'plus a wipe spanning the still-visible run of the row', sel: '.reveal-item.reveal-masked',
      has: { 'mask-image': /linear-gradient\(to bottom, transparent 0, transparent var\(--vis-start/ } },
    { why: 'revealed rows are whole', sel: '.reveal-item.reveal-in', has: { '--dissolve': '0', transform: 'none' } },
    { why: 'chat rows ride the reveal, not chatMsgIn: a filled `animation: … both` would out-rank the reveal\'s transform',
      match: /\.chat-msg/, lacks: [['animation', /chatMsgIn/]] },
    { why: 'attachment chips keep their own entrance', sel: '.chat-attach-chip', has: { animation: /^chatMsgIn/ } },
    { why: 'reduced motion shows every row whole, mask and all', at: REDUCED, sel: '.reveal-item',
      has: { '--dissolve': '0 !important', 'mask-image': 'none !important' } },
  ],
  // Each icon mimes its own action (config/iconMotion.json); what is shared is the trigger: the `--ic-on` latch and
  // `--ic-play`. The fold chevrons opt out as an ATTRIBUTE, so the rule stays at class specificity and the
  // reduced-motion override can still outrank it; a face mid-swap owns its own animation-name.
  'icon trigger: one latch for every icon, and rest under reduce and None': [
    { why: 'the one-size-fits-all tilt+swell must not come back', match: /./, values: /rotate\(-7deg\) scale\(1\.14\)/ },
    { why: 'the general branch reaches the PARTS, not just the glyph; it flips the hold latch and starts the settle play, '
      + 'and moves nothing itself — the per-icon rules do',
      match: new RegExp(`^\\|.*:is\\(button, \\.btn-icon[^|]*:not\\(\\.is-loading\\):not\\(\\.swapping\\)[^|]*:hover ${esc(ICON_PARTS)}`),
      has: { '--ic-on': '1', 'animation-name': 'var(--ic-play, none)' }, lacks: ['transform'] },
    { why: "a submenu parent's hover reaches only its OWN icon, never a nested flyout's; the chevrons keep their idiom",
      match: /^\|.*\.ctx-item:not\(\.is-loading\):not\(\.swapping\):not\(\[id\^="toggle-"\]\):hover > :is\(\.ctx-icon, \.ctx-check\)/,
      has: { '--ic-on': '1' } },
    { why: 'as an attribute, so the rule stays at class specificity', match: /:not\(#toggle-coord-panel\)/, min: 0, absent: true },
    { why: 'a glyph already animating owns its transform outright',
      sel: '.is-loading .ic, .is-loading .ic *, .swapping > svg, .swapping > svg *', has: { transition: 'none' } },
    { why: 'the hover move is cancelled under the preference: every glyph in its rest pose', at: REDUCED,
      sel: '.ic, .draw-mode-icon, .ic *, .draw-mode-icon *',
      has: { '--ic-on': '0 !important', 'animation-name': 'none !important', transition: 'none !important' } },
    { why: 'nothing here outranks the fold chevrons’ own rotation (STATE: rotate(180deg) says the panel is folded)',
      match: new RegExp(`^${esc(REDUCED)}\\|.*\\.ic\\b`), lacks: [['transform', /none !important/]] },
    { why: 'a hover under None no longer snaps the glyph into its pose; the fold chevrons keep their state rotation',
      sel: `:root[data-motion="none"] ${ICON_PARTS}`, has: { '--ic-on': '0 !important', 'animation-name': 'none !important' },
      lacks: [['transform', /none !important/]] },
  ],
  // A filter has an arrival and no exit at all: the rows that are left arrive — that is the whole effect.
  'filter entrance: an arrival, no exit': [
    { why: 'nothing plays a filtered-out row out any more', match: /\.filter-leaving/, min: 0, absent: true },
    { why: '…and its keyframes are gone with it', match: /rowFilterOut/, min: 0, absent: true },
    { why: '…and nothing names them', match: /./, values: /rowFilterOut/ },
    { why: 'the rows that are left arrive', sel: '.filter-entering', has: { animation: /^rowFilterIn 0\.34s/ } },
    { why: 'the rows that are left arrive — that is the whole effect', at: '@keyframes rowFilterIn', sel: 'from',
      has: { opacity: '0', transform: 'translateY(-4px)' } },
    { why: 'reduced motion plays no entrance', at: REDUCED, sel: '.filter-entering', has: { animation: 'none' } },
  ],
  // The folds keep a plain ease-out, and visibility (what takes the collapsed toolbar out of the tab order) holds for
  // the whole fold; the view transition is the wipe alone.
  'folds and the theme wipe: the fold timing, and no UA group/old default': [
    { why: 'the fold is the slower, settling kind', sel: ':root', cmp: { prop: '--fold-ms', op: '>=', value: 300 } },
    { why: 'the visibility delay must be the fold duration itself, not a copied constant', sel: '#controls-body.hidden',
      has: { transition: /visibility 0s linear var\(--fold-out-ms\)/ } },
    { why: 'every collapsing part (#controls-body, .coordinates-panel, #coord-body, .coord-tabs) opts out under reduced motion',
      at: REDUCED, sel: '#controls-body, #controls-body.hidden, #coord-body, #toggle-controls .ic, #toggle-coord-panel .ic, '
        + '.canvas-viewport, .controls-topbar, .controls-wrapper, .coord-tabs, .coordinates-panel, .info',
      has: { transition: 'none !important' } },
    { why: 'the folds\' suppression class is real CSS, on both folds and their fading children',
      sel: '#controls-body.fold-instant, #controls-body.fold-instant > *, .coordinates-panel.fold-instant, '
        + '.coordinates-panel.fold-instant #coord-body, .coordinates-panel.fold-instant #toggle-coord-panel .ic, '
        + '.coordinates-panel.fold-instant .coord-tabs', has: { transition: 'none !important' } },
    { why: 'the UA group animation would retime the pair under the wipe', sel: '::view-transition-group(root)',
      has: { animation: 'none' } },
    { why: 'the old snapshot sits under the wipe, unanimated', sel: '::view-transition-old(root)',
      has: { 'z-index': '0', animation: 'none' } },
  ],
  // The surface dust (js/ui/motion/): the surface waits behind its cloud and hands over to it; the layer never takes a
  // click or moves the page; reduced motion shows no cloud and no veil.
  'surface dust: the hand-over, an inert layer, under the chat when asked': [
    { why: 'the surface waits behind its dust', match: /^@keyframes surfaceForm\|0%, \d+%$/, has: { opacity: '0' } },
    { why: 'the surface waits behind its dust', at: '@keyframes surfaceForm', sel: '100%', has: { opacity: '1' } },
    { why: 'and hands over to it on the way out', at: '@keyframes surfaceLeave', sel: '0%', has: { opacity: '1' } },
    { why: 'and hands over to it on the way out', match: /^@keyframes surfaceLeave\|100%, \d+%$/, has: { opacity: '0' } },
    { why: 'the forming surface rides the dust clock', sel: '.dust-driven.surface-forming',
      has: { animation: /^surfaceForm var\(--dust-ms, \d+ms\) linear both !important$/ } },
    { why: 'the leaving surface rides the dust clock', sel: '.dust-driven.surface-leaving',
      has: { animation: /^surfaceLeave var\(--dust-ms, \d+ms\) linear both !important$/ } },
    { why: 'the cloud cross-fades with the surface: a scatter cannot start on a hard cut',
      sel: '.disintegrate-host.dust-leaving', has: { animation: /^dustHostIn / } },
    { why: 'the cloud cross-fades with the surface: a gather cannot end on a flat slab of the panel\'s colour',
      sel: '.disintegrate-host.dust-forming', has: { animation: /^dustHostOut / } },
    { why: 'out of flow — no reflow, ever — and never takes a click', sel: '.disintegrate-host',
      has: { position: 'fixed', 'pointer-events': 'none' } },
    { why: 'the box is measured with its own entrance suppressed, or every mote is icon-sized', sel: '.dust-driven',
      has: { animation: 'none !important' } },
    { why: 'an ordinary cloud (a chat menu) still flies over the chat', sel: '.disintegrate-host',
      cmp: { prop: 'z-index', op: '>', sel: 'stencil-chat-panel' } },
    { why: 'a page surface cloud sits under the chat panel', sel: '.disintegrate-host.dust-below-chat',
      cmp: { prop: 'z-index', op: '<', sel: 'stencil-chat-panel' } },
    { why: 'reduced motion: no cloud', at: REDUCED, sel: '.disintegrate-host', has: { display: 'none' } },
    { why: 'reduced motion: no veil — the surface simply is, or is not', at: REDUCED,
      sel: '.dust-driven, .dust-driven.surface-forming, .dust-driven.surface-leaving', has: { animation: 'none !important' } },
  ],
});
