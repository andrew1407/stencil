// The host made this guest a viewer mid-gesture on the host's project (pair contract §6b): the touch
// or hold in flight is dropped and the edit abandoned, so the release that follows commits nothing.
import { subscribe, EVENTS } from '../../../eventBus/appBus.js';
import { viewerLocked } from '../../../core/app/viewerLock.js';
import { abandonEdit } from '../../../core/pointer/abandon.js';

const TOUCH_EDITS = Object.freeze(['point', 'segment', 'tap']);

export const wireViewerOvertake = (app, target) => subscribe(EVENTS.pairChanged, () => {
  if (!viewerLocked(app)) return;
  const input = app.input;
  input?.abandonHold?.();
  if (TOUCH_EDITS.includes(input?.touchSession?.mode)) input.touchSession = null;
  abandonEdit(app);
}, target ? { target } : undefined);
