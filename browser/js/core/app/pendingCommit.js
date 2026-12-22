// The one debounced commit a burst of wheel steps or key repeats collapses into. An undo, redo or
// project switch lands it first; one whose picture or project changed under it is dropped, never
// pushed onto the next one's history.
import constants from '../../../../common/config/constants.json' with { type: 'json' };

const pending = new WeakMap();   // app → Map(key → { timer, run })

// `commit` once `key`'s burst has been quiet for DEBOUNCE.editCommitMs, replacing the one pending.
export const commitLater = (app, key, commit) => {
  let byKey = pending.get(app);
  if (!byKey) pending.set(app, (byKey = new Map()));
  clearTimeout(byKey.get(key)?.timer);
  const image = app.originalImage, project = app.activeProjectId;
  const run = () => {
    byKey.delete(key);
    if (app.originalImage === image && app.activeProjectId === project) commit();
  };
  byKey.set(key, { timer: setTimeout(run, constants.DEBOUNCE.editCommitMs), run });
};

// Every pending commit, now; one a commit before it dropped (its step holds the state) stays dropped.
export const flushCommits = (app) => {
  const byKey = pending.get(app);
  if (!byKey) return;
  for (const [key, entry] of [...byKey]) {
    if (byKey.get(key) !== entry) continue;
    clearTimeout(entry.timer);
    entry.run();
  }
};

// Cancels every pending commit: a history step just pushed already holds what they would have.
export const dropCommits = (app) => {
  const byKey = pending.get(app);
  if (!byKey) return;
  for (const { timer } of byKey.values()) clearTimeout(timer);
  byKey.clear();
};

// How many commits wait.
export const pendingCommits = (app) => pending.get(app)?.size ?? 0;
