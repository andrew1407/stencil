// A viewer guest (pair contract §6b) on its host's project changes nothing there: the one predicate
// every mutator asks and the one reason each gives — toasted once from the UI, thrown by the
// scripting facade. Desktop twin: app/pair/PairTarget.hpp VIEW_ONLY.
import { notify } from '../../utils.js';

export const VIEW_ONLY = 'View only — the host lets you look, not edit';

// `link`: the open project's, unless a stored project passes its own.
export const viewerLocked = (app, link = app.remoteLink) => !!app.pairing?.viewing?.(link);

// True when refused; the toast is keyed, so a burst of refusals says it once.
export const viewerRefuses = (app, link = app.remoteLink) => {
  if (!viewerLocked(app, link)) return false;
  notify(VIEW_ONLY, 'fail', { key: 'viewer-lock' });
  return true;
};

// Whether an editing gesture stops here: a viewer is told why; a comparison view refuses silently.
export const refusesEdit = (app) => viewerRefuses(app) || app.compareReadOnly();
// The same, asked silently (a drag lighting its targets): true when an edit may land now.
export const canEdit = (app) => !viewerLocked(app) && !app.compareReadOnly?.();

export const assertEditable = (app, link = app.remoteLink) => {
  if (viewerLocked(app, link)) throw new Error(`stencil: ${VIEW_ONLY}`);
};

// A viewer writes nothing to its host at all (§6b): no new project, save, move or copy goes there.
export const hostReadOnly = (app) => viewerLocked(app, { address: app.pairing?.state?.address });
export const assertHostWritable = (app, address) => assertEditable(app, { address });
