// The worker end of a content script's storage access (background/handlers/pageStore.js), run
// over the installed chrome stub: a `respond` that answers STORE_READ and PAGE_SET_FILTERS as the
// worker would, and the STORE_CHANGED push a storage change sends every tab.
import { pageStoreHandlers, contentChanges } from '../../src/background/handlers/pageStore.js';

export const STORE_READ = 'stencil-store-read';
export const STORE_CHANGED = 'stencil-store-changed';

// `fallback` answers every other message (undefined = the MV3 no-listener resolution).
export const workerRespond = (fallback) => (m) => {
  const handler = m && Object.hasOwn(pageStoreHandlers, m.type) ? pageStoreHandlers[m.type] : null;
  if (!handler) return fallback ? fallback(m) : Promise.resolve();
  return new Promise((resolve) => {
    if (handler(m, {}, resolve) !== true) resolve(undefined);
  });
};

// Hands `listeners` (chrome.runtime.onMessage) what the worker pushes for one storage change.
export const pushChange = (listeners, area, changes) => {
  const kept = contentChanges(changes, area);
  if (kept) for (const fn of [...listeners]) fn({ type: STORE_CHANGED, area, changes: kept }, {}, () => {});
  return kept;
};

// The messages a content script sent that are not its storage reads.
export const relayed = (sent) => sent.filter((m) => m && m.type !== STORE_READ);
