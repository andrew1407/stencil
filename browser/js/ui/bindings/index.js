// DOM event wiring for the toolbars, keyboard and canvas — one file per control group.
// Pure glue: each binding takes the app and attaches listeners to the app's public
// methods. Nothing here holds state beyond a gesture's own (arrow-pan keys + rAF,
// smooth-zoom target); nothing in js/core/ touches the DOM to do it.
import { wireCanvasScrollbars } from '../canvas/scrollbars.js';
import { wireScrollbarHover } from '../control/scrollbarHover.js';
import { enhanceAllSelects } from '../control/customSelect.js';
import { installDblReset } from '../control/reset/dblReset.js';
import { wireColorDrag } from '../drag/colorDrag.js';
import { wireNumberDrag } from '../drag/value/numberDrag.js';
import { IMAGE_SELECTS, listDragOut } from '../drag/listItemDrag.js';
import { selectLift } from '../drag/value/selectDrag.js';
import { wireStyleControls } from './controls/styleControls.js';
import { wireSelectionPanelControls } from './selectionPanel.js';
import { wirePageAndDisplayControls } from './controls/pageAndDisplay.js';
import { wireFormulaControls } from './controls/formula.js';
import { wireToolbarButtons } from './controls/toolbarButtons.js';
import { wireAssistantLock } from './controls/assistantLock.js';
import { wireZoomControls } from './viewport/zoom.js';
import { wireScrollPersist } from './viewport/scrollPersist.js';
import { wireTheme } from './theme.js';
import { wireKeyboard } from './keys/keyboard.js';
import { wireArrowPan } from './viewport/arrowPan.js';
import { wireDropPaste } from './dropPaste.js';
import { wirePrint } from './print.js';
import { wireCanvasPointer } from './canvasPointer.js';
import { wireViewerOvertake } from './pointer/viewerOvertake.js';
import { wireHoverResync } from './pointer/hoverResync.js';
import { wireSmoothZoom } from './viewport/smoothZoom.js';
import { wireTypedWords } from './keys/typedWords.js';
import { wireDrawDoublePress } from './keys/drawDoublePress.js';
import { wireCoordLatch } from './keys/coordLatch.js';
import { wireEscapeFirst } from './keys/escapeFirst.js';
import { wireControlState } from '../control/state.js';
import { beginQuarterTurn } from '../motion/quarterTurn.js';
import { beginMirrorFlip } from '../motion/mirrorFlip.js';
import { TUNE } from '../motion/tune.js';
import { motionMs, motionMode } from '../motion/motionPrefs.js';

// Wire each cohesive control group in source order: document-level listener dispatch
// order depends on it.
export function wireControls(app) {
  wireControlState(app);
  wireStyleControls(app);
  wireSelectionPanelControls(app);
  wirePageAndDisplayControls(app);
  wireFormulaControls(app);
  wireToolbarButtons(app);
  wireAssistantLock();
  wireZoomControls(app);
  wireScrollPersist(app);
  wireTheme(app);
  wireKeyboard(app);
  wireDrawDoublePress(app);
  wireCoordLatch(app);
  wireEscapeFirst(app);
  wireArrowPan(app);
  wireDropPaste(app);
  wirePrint(app);
  // The canvas gets its own overlay bars (js/ui/canvas/scrollbars.js); every other
  // scrollable's native thumb takes the accent only under the pointer (utils.js).
  wireCanvasScrollbars(document.getElementById('canvas-viewport'));
  wireScrollbarHover();
  wireCanvasPointer(app);
  wireViewerOvertake(app);
  wireHoverResync();
  wireSmoothZoom(app);
  app.zoomInstant = () => motionMode() === 'none';   // fit and ± zooms land at once under motion None
  wireTypedWords(app);
  // Both orientation flights run on the quarter turn's clock, the canvas's zoom ease held off.
  const flight = (canvas) => ({ ms: motionMs(TUNE.ROTATE_MS), easing: TUNE.ROTATE_EASING,
    onStart: () => canvas.classList.add('zoom-no-transition'),
    onEnd: () => canvas.classList.remove('zoom-no-transition') });
  app.quarterTurn = () => {
    const canvas = app.canvas, box = canvas.parentElement;
    return beginQuarterTurn(box, { ...flight(canvas), viewport: box?.closest('.canvas-viewport') });
  };
  app.mirrorFlip = () => beginMirrorFlip(app.canvas.parentElement, flight(app.canvas));
  installDblReset(document);
  wireColorDrag(app);
  wireNumberDrag(app);
  // Last, so every select the layout rendered wears the app's own dropdown rather than the OS
  // one; a second pass over an already-enhanced select is a no-op.
  enhanceAllSelects(document, {
    search: ['page-size'],
    preview: (sel) => {
      const key = IMAGE_SELECTS[sel.id];
      return key ? (v) => app.settings.preview(key, v) : null;
    },
    dragOut: (sel) => listDragOut(app, sel),
    lift: (sel) => selectLift(app, sel),
  });
}
