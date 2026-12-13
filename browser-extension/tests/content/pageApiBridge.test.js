// Tests for the page-API relay bridge (src/content/pageApiBridge.js) — an ISOLATED-world IIFE
// sharing the page's message bus with the MAIN-world window.stencil API and relaying its requests
// to the service worker. It is a trust boundary: only same-window messages tagged
// `stencil-page-api` and carrying a message are relayed.

import { test } from 'node:test';
import assert from 'node:assert/strict';
import { relayed } from '../helpers/storeWorker.js';
import { MSG, SRC_PAGE_API, loadBridge, relay, setupEnv, tick } from '../helpers/pageBridgeEnv.js';

test('relays a well-formed tagged, same-window API message verbatim to the SW', async () => {
  const { sent, dispatch } = setupEnv();
  await loadBridge();
  sent.length = 0;

  const m = { type: MSG.PAGE_OPEN, url: 'https://cdn.example/a.png', name: 'a.png' };
  dispatch({ source: SRC_PAGE_API, message: m });
  assert.equal(relayed(sent).length, 1);
  assert.deepEqual(relayed(sent)[0], m);   // relayed verbatim (same object contents)
});

test('drops messages that fail the source/message/window gate', async () => {
  const { sent, dispatch, win } = setupEnv();
  await loadBridge();
  sent.length = 0;

  dispatch(relay(MSG.PAGE_OPEN), {});                                  // e.source !== window (different window)
  dispatch(relay(MSG.PAGE_OPEN), { notThe: 'win' });                  // cross-window object
  dispatch({ source: 'some-other-tag', message: { type: MSG.PAGE_OPEN } });   // wrong source tag
  dispatch({ message: { type: MSG.PAGE_OPEN } });                     // absent source tag
  dispatch({ source: SRC_PAGE_API });                                // missing message
  dispatch({ source: SRC_PAGE_API, message: null });                 // null message
  dispatch(null);                                                     // no data at all
  dispatch(undefined);

  assert.equal(relayed(sent).length, 0, 'nothing relayed to the service worker');
});

test('other message types (PAGE_PIN, PAGE_CROP) are relayed verbatim', async () => {
  const { sent, dispatch } = setupEnv();
  await loadBridge();
  sent.length = 0;

  const pin = { type: MSG.PAGE_PIN, pin: true, url: 'https://cdn.example/b.png' };
  const crop = { type: MSG.PAGE_CROP, url: 'https://cdn.example/c.png', landscape: true };
  dispatch({ source: SRC_PAGE_API, message: pin });
  dispatch({ source: SRC_PAGE_API, message: crop });
  assert.deepEqual(relayed(sent), [pin, crop]);
});

// Runs on every page browsed when the page API is on, and `e.source === window` only proves
// same-document — unrestricted, any site could post the cross-tab types.
test('the relay is a whitelist: cross-tab types from a page never reach the SW', async () => {
  const { sent, dispatch } = setupEnv();
  await loadBridge();
  sent.length = 0;

  for (const type of ['stencil-scan-tab', 'stencil-source-tabs', 'stencil-editor-list', 'stencil-editor-focus-tab', 'stencil-editor-import'])
    dispatch({ source: SRC_PAGE_API, message: { type, tabId: 7 } });
  assert.deepEqual(relayed(sent), []);

  // The page API's own surface still relays.
  dispatch({ source: SRC_PAGE_API, message: { type: MSG.PAGE_CROP, url: 'https://cdn/a.png' } });
  assert.equal(relayed(sent).length, 1);
});

test('a desktop hand-off is relayed only under a live user gesture', async () => {
  const { sent, dispatch } = setupEnv();
  await loadBridge();
  const activation = { isActive: false };
  Object.defineProperty(globalThis.navigator, 'userActivation', { value: activation, configurable: true });
  try {
    await tick();
    sent.length = 0;
    dispatch(relay(MSG.PAGE_OPEN, { url: 'https://cdn.example/a.png', desktop: true }));
    assert.equal(sent.length, 0, 'no gesture: dropped');
    dispatch(relay(MSG.PAGE_OPEN, { url: 'https://cdn.example/a.png' }));
    assert.equal(sent.length, 1, 'an editor open needs none');
    dispatch(relay(MSG.PAGE_OPEN, { url: 'https://cdn.example/a.png', newTab: true }));
    assert.equal(sent[1].newTab, false, 'no gesture: a new tab stays in the page\'s modal');
    activation.isActive = true;
    dispatch(relay(MSG.PAGE_OPEN, { url: 'https://cdn.example/a.png', desktop: true }));
    assert.equal(sent.length, 3);
    dispatch(relay(MSG.PAGE_OPEN, { url: 'https://cdn.example/a.png', newTab: true }));
    assert.equal(sent[3].newTab, true);
  } finally {
    delete globalThis.navigator.userActivation;
  }
});

test('an orphaned page bridge stands down at its next message; the reloaded copy binds in its place', async () => {
  const { listeners, dispatch, win, sent } = setupEnv();
  await loadBridge();
  const count = () => Object.values(listeners).reduce((n, fns) => n + fns.length, 0);
  const before = count();
  globalThis.chrome.runtime.id = undefined;
  dispatch(relay(MSG.PAGE_OPEN));
  assert.equal(count(), 0);
  assert.equal(win.__stencilPageBridge, undefined);
  globalThis.chrome.runtime.id = 'stencil-ext';
  await loadBridge();
  assert.equal(count(), before);
  sent.length = 0;
  dispatch(relay(MSG.PAGE_OPEN));
  assert.equal(relayed(sent).length, 1, 'the new copy relays');
});

