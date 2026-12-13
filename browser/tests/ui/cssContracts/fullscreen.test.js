// CSS contracts (tests/helpers/cssContract.js): the declarations a re-pin of tests/pins/css.json may never drop, as rows
// over the same file-blind inventory, one test per area. The fullscreen layer (css/components/fullscreen.css).
import { cssContractTests } from '../../helpers/cssContract.js';
import { POINTS_DUST_IN_MS } from '../../../js/ui/fullscreen/panels.js';

const EASE = '0.25s ease';
const SLIDE = `transform ${EASE}, opacity ${EASE}`;
const DRAG_FREEZE = 'body:is(:has(#fs-panel-resizer.dragging), :has(stencil-chat-panel.chat-gesturing)) '
  + ':is(#fs-points-panel, #fs-panel-resizer, #fs-controls-panel, #fs-selection-panel, .canvas-viewport)';

cssContractTests({
  // The hover panels' reveal bands, their slides and follows, and the handle that rides with the list
  // (tests/ui/fullscreen/fullscreenPanels.test.js, fullscreenPlacement.test.js).
  'fullscreen panels: reveal bands, slides, the list\'s handle': [
    { why: 'the bands the stylesheet starts from, so a cold entry and a synced one agree (FS_TOP_TRIGGER_PX)',
      sel: '#fs-top-trigger', has: { height: '30px' } },
    { why: 'the right band, FS_TRIGGER_PX', sel: '#fs-right-trigger', has: { width: '10px' } },
    { why: 'the stylesheet eases the strip to its new column', sel: '#fs-controls-panel',
      has: { transition: `${SLIDE}, left ${EASE}, width ${EASE}` } },
    { why: 'the list eases to its new column, pushed down by the overlay\'s foot and shifted by the dock',
      sel: '#fs-points-panel', has: { transition: `${SLIDE}, right ${EASE}, top ${EASE}`,
        top: 'var(--fs-sel-bottom, 0px)', right: 'var(--fs-dock-right, 0px)' } },
    { why: 'the handle eases with the list, below the overlay, past the list\'s own width', sel: '#fs-panel-resizer',
      has: { transition: `${SLIDE}, right ${EASE}, top ${EASE}`, top: 'var(--fs-sel-bottom, 0px)',
        right: 'calc(clamp(240px, var(--coord-panel-width, var(--coord-panel-default)), 86vw) + var(--fs-dock-right, 0px))' } },
    { why: 'the overlay eases to its new column', sel: '#fs-selection-panel',
      has: { transition: `top ${EASE}, left ${EASE}, width ${EASE}` } },
    { why: 'under the dust the slide is the motes\', but the follow still eases', sel: '#fs-controls-panel.dust-driven',
      has: { transition: `left ${EASE}, width ${EASE}` } },
    { why: 'the list\'s follow, under the dust', sel: '#fs-points-panel.dust-driven', has: { transition: `right ${EASE}, top ${EASE}` } },
    { why: 'the drag handle under the dusted list: no slide of its own, only the follow',
      sel: 'body.fullscreen-mode #fs-points-panel.dust-driven ~ #fs-panel-resizer', has: { transition: `right ${EASE}, top ${EASE}` } },
    { why: 'the handle forms with the list, on the list\'s own clock (POINTS_DUST_IN_MS)',
      sel: 'body.fullscreen-mode #fs-points-panel.surface-forming ~ #fs-panel-resizer',
      has: { animation: `surfaceForm ${POINTS_DUST_IN_MS}ms linear both` } },
    { why: 'and leaves with it', sel: 'body.fullscreen-mode #fs-points-panel.surface-leaving ~ #fs-panel-resizer',
      has: { opacity: '0', 'pointer-events': 'none' } },
  ],
  // The pointer zones and the canvas under them (tests/ui/fullscreen/zones.test.js, fullscreenKinds.test.js).
  'fullscreen zones: a panel away is never hit, a drag freezes every edge': [
    { why: 'a panel away or leaving is never under the pointer: over where it stood, a hover re-formed it',
      sel: '#fs-controls-panel:is(:not(.fs-panel-visible), .fs-panel-leaving), #fs-points-panel:is(:not(.fs-panel-visible), .fs-panel-leaving)',
      has: { 'pointer-events': 'none' } },
    { why: 'the auto-hidden chat, leaving, is never hit either',
      sel: 'body.fullscreen-mode stencil-chat-panel.chat-fs-autohide.fs-panel-leaving', has: { 'pointer-events': 'none' } },
    { why: 'under a drag every fullscreen edge tracks the pointer: an eased right/left/width trailed the handle',
      sel: DRAG_FREEZE, has: { transition: 'none !important' } },
    { why: 'a chat docked, moved or gone eases the fullscreen canvas over: it snapped across while the chat flew',
      sel: 'body.fullscreen-mode .canvas-viewport', has: { transition: /inset 0\.51s ease/ } },
    { why: 'the shrinking box leaving fullscreen wears the kept ground',
      sel: 'body:not(.fullscreen-mode) .canvas-viewport.flip-active', has: { background: 'var(--fs-ground, var(--bg-page))' } },
  ],
});
