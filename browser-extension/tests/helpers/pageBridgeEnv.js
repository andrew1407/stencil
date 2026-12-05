// The stub page the pageApiBridge*.test.js suites run src/content/pageApiBridge.js against: an
// ISOLATED-world script with no exports, so stubs go on globalThis and it is imported per ?case=.
// Its storage is the worker's: runtime.sendMessage answers through the real pageStore handlers.
import { installChromeStub } from './chromeStub.js';
import { workerRespond } from './storeWorker.js';

export const SRC_PAGE_API = 'stencil-page-api';
export const MSG = { PAGE_REQUEST_SYNC: 'stencil-page-request-sync', PAGE_SET_FILTERS: 'stencil-page-set-filters', PAGE_OPEN: 'stencil-page-open', PAGE_CROP: 'stencil-page-crop', PAGE_PIN: 'stencil-page-pin' };
export const FILTERS_KEY = 'popupFilters';
export const DEFAULTS = {
  search: '', regex: false, minW: null, maxW: null, minH: null, maxH: null,
  includeImg: true, includeBg: true, includeVideo: true, includePosters: true, includeMeta: true, disabledFormats: [],
};

export const setupEnv = () => {
  const listeners = {};
  const win = {
    addEventListener(type, fn) { (listeners[type] ||= []).push(fn); },
    removeEventListener(type, fn) { listeners[type] = (listeners[type] || []).filter((f) => f !== fn); },
    dispatchEvent(ev) { for (const fn of [...(listeners[ev.type] || [])]) fn(ev); return true; },
    postMessage() {},          // syncAll() pushes state via postMessage — inert here
  };
  // Deliver a window 'message'. `source` defaults to the bridge's own window (same-window).
  const dispatch = (data, source = win) => { for (const fn of [...(listeners.message || [])]) fn({ source, data }); };
  globalThis.window = win;
  globalThis.location = { href: 'https://site.example/page' };
  const stub = installChromeStub({ respond: workerRespond() });
  // sent = runtime.sendMessage payloads; storageSets = local.set payloads (the worker's writes).
  return { sent: stub.sent, storageSets: stub.sets, win, dispatch, listeners, runtimeListeners: stub.runtimeListeners };
};

export const tick = () => new Promise((r) => setTimeout(r, 0));

let caseId = 0;
export const loadBridge = async () => {
  const id = caseId++;
  await import(`../../src/content/orphan.js?case=${id}`);   // registered ahead of the bridge
  await import(`../../src/content/pageApiBridge.js?case=${id}`);
};

export const relay = (type, extra = {}) => ({ source: SRC_PAGE_API, message: { type, ...extra } });

