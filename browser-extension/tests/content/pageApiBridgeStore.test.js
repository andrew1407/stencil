// The page-API bridge's storage (src/content/pageApiBridge.js): it reads through the worker
// (STORE_READ), writes the page's filters through it (PAGE_SET_FILTERS) and hears its pushes
// (STORE_CHANGED); the page sees its own site's pins and ledger, never the popup's search.

import { test } from 'node:test';
import assert from 'node:assert/strict';
import { pushChange, relayed, STORE_READ } from '../helpers/storeWorker.js';
import { DEFAULTS, FILTERS_KEY, MSG, loadBridge, relay, setupEnv, tick } from '../helpers/pageBridgeEnv.js';

test('the popup\'s search never reaches a page, and a page\'s write keeps it and plants no regex', async () => {
  const posted = [];
  const { win, storageSets, dispatch } = setupEnv();
  win.postMessage = (m) => posted.push(m);
  await chrome.storage.local.set({ [FILTERS_KEY]: { ...DEFAULTS, search: 'private-query', regex: false, minW: 5 } });
  await loadBridge();
  await tick();
  const pushed = posted.filter((m) => m.source === 'stencil-page-filters');
  assert.ok(pushed.length >= 1);
  for (const m of pushed) {
    assert.ok(!('search' in m.filters) && !('regex' in m.filters));
    assert.equal(m.filters.minW, 5);
  }
  storageSets.length = 0;
  dispatch(relay(MSG.PAGE_SET_FILTERS, { filters: { search: '(a+)+$', regex: true, minW: 9 } }));
  await tick();
  assert.deepEqual(storageSets.at(-1), { [FILTERS_KEY]: { ...DEFAULTS, search: 'private-query', minW: 9 } });
});

test('PAGE_REQUEST_SYNC reads through the worker and PAGE_SET_FILTERS is the worker\'s bounded write', async () => {
  const { sent, storageSets, dispatch } = setupEnv();
  await loadBridge();
  await tick();
  sent.length = 0;
  storageSets.length = 0;

  // A sync request re-reads through the worker and relays nothing else.
  dispatch(relay(MSG.PAGE_REQUEST_SYNC));
  assert.deepEqual(sent.map((m) => m.type), [STORE_READ, STORE_READ]);
  assert.equal(relayed(sent).length, 0);

  // A filter write lands in shared storage (which feeds the popup) in the popup's shape alone,
  // whatever else the page put in it; the search is never the page's to set.
  sent.length = 0;
  dispatch(relay(MSG.PAGE_SET_FILTERS, { filters: { minW: 200, search: 'cat', junk: { deep: 1 } } }));
  await tick();
  assert.deepEqual(sent.map((m) => m.type), [MSG.PAGE_SET_FILTERS]);
  assert.equal(storageSets.length, 1);
  assert.deepEqual(storageSets[0], { [FILTERS_KEY]: { ...DEFAULTS, minW: 200 } });

  // A missing/undefined filters payload writes the defaults.
  dispatch(relay(MSG.PAGE_SET_FILTERS));
  await tick();
  assert.deepEqual(storageSets[1], { [FILTERS_KEY]: DEFAULTS });
});

test('a page\'s filter write is bounded and typed; a non-object writes nothing', async () => {
  const { storageSets, dispatch } = setupEnv();
  await loadBridge();
  storageSets.length = 0;
  dispatch(relay(MSG.PAGE_SET_FILTERS, { filters: 'not an object' }));
  dispatch(relay(MSG.PAGE_SET_FILTERS, { filters: [1, 2] }));
  await tick();
  assert.equal(storageSets.length, 0);
  dispatch(relay(MSG.PAGE_SET_FILTERS, { filters: {
    search: 'x'.repeat(5000), regex: 'yes', minW: -4, maxW: Infinity, includeImg: false,
    disabledFormats: ['png', 'x'.repeat(100), 7, ...Array(50).fill('gif')],
  } }));
  await tick();
  const f = storageSets[0][FILTERS_KEY];
  assert.equal(f.search, '');
  assert.equal(f.regex, false);
  assert.equal(f.minW, null);
  assert.equal(f.maxW, null);
  assert.equal(f.includeImg, false);
  assert.ok(f.disabledFormats.length <= 32 && f.disabledFormats.every((x) => typeof x === 'string' && x.length <= 16));
});

test('the opened-in-Stencil ledger a page is shown holds only its own site\'s entries', async () => {
  const posted = [];
  const { win } = setupEnv();
  win.postMessage = (m) => posted.push(m);
  globalThis.chrome.storage.local.get = async () => ({ 'stencil-opened': [
    { source: 'https://cdn.example/mine.png', resource: 'https://site.example/a' },
    { source: 'https://other.example/theirs.png', resource: 'https://bank.example/statement' },
  ] });
  await loadBridge();
  await new Promise((r) => setTimeout(r, 0));
  const edited = posted.find((m) => m.source === 'stencil-page-edited');
  assert.deepEqual(edited.sources, ['https://cdn.example/mine.png']);
});

test('a storage change reaches the page as the worker\'s push, scoped to this site', async () => {
  const posted = [];
  const { win, runtimeListeners } = setupEnv();
  win.postMessage = (m) => posted.push(m);
  await loadBridge();
  await tick();
  posted.length = 0;
  pushChange(runtimeListeners, 'local', {
    'stencil-pinned': { newValue: [{ site: 'https://site.example', source: 'https://cdn/p.png' }, { site: 'https://x.example', source: 'https://cdn/q.png' }] },
    llmSettings: { newValue: { apiKey: 'sk-secret' } },
  });
  assert.deepEqual(posted, [{ source: 'stencil-page-pins', sources: ['https://cdn/p.png'] }]);
  assert.ok(!JSON.stringify(posted).includes('sk-secret'));
  pushChange(runtimeListeners, 'sync', { highlightColor: { newValue: '#123456' } });
  await chrome.storage.local.set({});
  await tick();
  assert.equal(posted.at(-1).source, 'stencil-page-hl-color');
});

test('the bridge never reads chrome.storage itself: with no storage it still syncs through the worker', async () => {
  const posted = [];
  const { win } = setupEnv();
  win.postMessage = (m) => posted.push(m);
  Object.defineProperty(globalThis.chrome, 'storage', { get: () => { throw new Error('content scripts have no storage'); }, configurable: true });
  const pins = [{ site: 'https://site.example', source: 'https://cdn/p.png' }];
  globalThis.chrome.runtime.sendMessage = async (m) => (m.type === STORE_READ
    ? { ok: true, values: { 'stencil-pinned': pins, highlightColor: '#abcdef' } } : undefined);
  await loadBridge();
  await tick();
  assert.deepEqual(posted.find((m) => m.source === 'stencil-page-pins').sources, ['https://cdn/p.png']);
  assert.equal(posted.find((m) => m.source === 'stencil-page-hl-color').color, '#abcdef');
});
