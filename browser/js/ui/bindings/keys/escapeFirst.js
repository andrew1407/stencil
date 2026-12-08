// What Escape cancels before anything else hears it: a Shift+drag zoom band in flight, with any
// modifier held, and in fullscreen the selection ahead of the mode. Desktop twin: WindowEventsChrome.cpp.
import { cancelZoomRect } from '../../../core/pointer/abandon.js';
import { selectedIndices } from '../../../core/line/selection.js';

// The presses that dropped a selection: the fullscreen layer stays up for them, whichever listener ran first.
const dropped = new WeakSet();

// True when this press dropped (or already dropped) a selection.
export const dropSelectionOnEscape = (app, e) => {
  if (e && dropped.has(e)) return true;
  if (!selectedIndices(app).length && app.coordLineIdx < 0) return false;
  app.deselectLine();
  if (e) dropped.add(e);
  return true;
};

// A window-capture listener, so it runs ahead of the popups', the windows' and the fullscreen layer's.
export function wireEscapeFirst(app, win = window) {
  const onKey = (e) => {
    if (e.key !== 'Escape' || !cancelZoomRect(app)) return;
    e.preventDefault();
    e.stopPropagation();
    if (app.canvas) app.canvas.style.cursor = e.shiftKey ? 'zoom-in' : 'crosshair';
  };
  win.addEventListener('keydown', onKey, true);
  return () => win.removeEventListener('keydown', onKey, true);
}
