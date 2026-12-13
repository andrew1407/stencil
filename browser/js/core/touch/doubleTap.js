// A touch tap on a point or a line outside drawing waits out the double-tap window before it selects: a second tap
// there shows the hover tooltip instead and selects nothing, so no bar opens above the canvas mid-gesture.
// Every other tap clicks at once (drag.js tapClickAt); a drawing double tap still breaks the chain.
import { canvasCoords } from '../pointer/canvasCoords.js';
import { nowMs } from '../draw/holdDrawView.js';
import { tapClickAt } from './drag.js';
import constants from '../../../../common/config/constants.json' with { type: 'json' };

const { doubleTapMs, pressSlopPx } = constants.POPOVER;
let waitingTap = null;   // { app, x, y, at, select, timer }: a first tap's selection, held for a second tap

const isOnShape = (app, st) => (st.mode === 'point' || st.mode === 'segment') && !app.isDrawing;

const isSecondTap = (app, x, y, at) => !!waitingTap && waitingTap.app === app
  && at - waitingTap.at <= doubleTapMs && Math.hypot(x - waitingTap.x, y - waitingTap.y) <= pressSlopPx;

export const dropWaitingTap = () => {
  clearTimeout(waitingTap?.timer);
  waitingTap = null;
};

const runWaitingTap = () => {
  const held = waitingTap;
  dropWaitingTap();
  held?.select();
};

const showTouchTip = (app, clientX, clientY) => {
  const { x, y } = canvasCoords(app, clientX, clientY);
  app.tooltip?.applyTouch(clientX, clientY, x, y);
};

export const tapAt = (app, e, st) => {
  const lifted = e.changedTouches?.[0] ?? {};
  const clientX = lifted.clientX ?? st.startX, clientY = lifted.clientY ?? st.startY;
  const at = nowMs();
  const isShapeTap = isOnShape(app, st);
  if (isShapeTap && isSecondTap(app, clientX, clientY, at)) {
    dropWaitingTap();
    showTouchTip(app, clientX, clientY);
    return;
  }
  runWaitingTap();
  const click = { changedTouches: [{ clientX, clientY }] };
  if (!isShapeTap) { tapClickAt(app, click, st); return; }
  // Drawing begun inside the window turns a held selection into nothing, never into a dropped point.
  const select = () => { if (!app.isDrawing) tapClickAt(app, click, st); };
  waitingTap = { app, x: clientX, y: clientY, at, select, timer: setTimeout(runWaitingTap, doubleTapMs) };
};
