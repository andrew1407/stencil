// popup/storageSync.js: what another open surface or the options page changes under an open
// panel, loaded in the panel rig and driven by storage.onChanged as Chrome would drive it.
import { test, before, after } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../helpers/popupRig.js';

const PAGE = 'https://site.example/page';
const IMG = 'https://cdn.example/a.png';
let rig;
let state;
const settle = async () => { for (let i = 0; i < 5; i++) await new Promise((r) => setImmediate(r)); };

before(async () => {
  rig = installPopupRig({ sync: { markOpened: true, showPinned: true } });
  await import('../../src/popup/storageSync.js');
  ({ state } = await import('../../src/popup/list/model.js'));
  state.activeUrl = PAGE;
  state.all = [{ src: IMG, kind: 'img', name: 'a.png', resource: PAGE, w: 1, h: 1 }];
});
const savedFetch = globalThis.fetch;
after(() => { globalThis.fetch = savedFetch; rig.restore(); });

test('the panel listens for storage changes from the moment it loads', () => {
  assert.equal(rig.chrome.changedListeners.length, 1);
});

test('another surface\'s pin shows on the row without a rescan', async () => {
  const pins = [{ site: 'https://site.example', source: IMG, resource: PAGE, name: 'a.png', t: 1 }];
  await chrome.storage.local.set({ 'stencil-pinned': pins });
  rig.change('local', { 'stencil-pinned': { newValue: pins } });
  await settle();
  assert.equal(state.all[0].pinned, true);
  await chrome.storage.local.set({ 'stencil-pinned': [] });
  rig.change('local', { 'stencil-pinned': { newValue: [] } });
  await settle();
  assert.equal(state.all[0].pinned, false);
});

test('a hand-off recorded elsewhere marks the row opened', async () => {
  const ledger = [{ source: IMG, resource: PAGE, name: 'a.png', projectId: 'p1', t: 1 }];
  await chrome.storage.local.set({ 'stencil-opened': ledger });
  rig.change('local', { 'stencil-opened': { newValue: ledger } });
  await settle();
  assert.ok(state.all[0].opened.length >= 1);
});

test('Options turning "mark opened" off clears every opened mark and its checkbox', async () => {
  await chrome.storage.sync.set({ markOpened: false });
  rig.change('sync', { markOpened: { newValue: false } });
  await settle();
  assert.equal(state.markOpened, false);
  assert.deepEqual(state.all[0].opened, []);
  assert.equal(rig.byId('f-mark-opened').checked, false);
  await chrome.storage.sync.set({ markOpened: true });
});

test('the hover highlight follows Options, its checkbox with it', async () => {
  rig.change('sync', { hoverHighlight: { newValue: true } });
  assert.equal(state.hoverHighlight, true);
  assert.equal(rig.byId('f-hover-hl').checked, true);
  rig.change('sync', { hoverHighlight: { newValue: false } });
  assert.equal(state.hoverHighlight, false);
  assert.equal(rig.byId('f-hover-hl').checked, false);
});

test('a new desktop scheme reaches the open-in cache the row menus read', async () => {
  await chrome.storage.sync.set({ desktopScheme: 'mystencil', telegramBotUsername: 'stencilbot' });
  rig.change('sync', { desktopScheme: { newValue: 'mystencil' } });
  await settle();
  assert.deepEqual(state.openIn, { desktopScheme: 'mystencil', telegramBotUsername: 'stencilbot' });
});

test('a change in an area or key the panel does not follow touches nothing', async () => {
  const before = JSON.stringify(state.all);
  rig.change('session', { 'stencil-pinned': { newValue: [] } });
  rig.change('local', { llmSettings: { newValue: {} } });
  await settle();
  assert.equal(JSON.stringify(state.all), before);
});

test('a server connection saved in Options is the panel\'s at once', async () => {
  const conns = [{ url: 'https://srv.example', token: '', credentialKind: '' }];
  await chrome.storage.local.set({ 'stencil-connections': conns });
  globalThis.fetch = async () => new Response('{"projects":[]}', { status: 200, headers: { 'content-type': 'application/json' } });
  rig.change('local', { 'stencil-connections': { newValue: conns } });
  await settle();
  assert.deepEqual(state.connections.map((c) => c.url), ['https://srv.example']);
  await chrome.storage.local.set({ 'stencil-connections': [] });
  rig.change('local', { 'stencil-connections': { newValue: [] } });
  await settle();
  assert.deepEqual(state.connections, []);
});

test('another panel\'s filter write lands in this panel\'s controls', async () => {
  rig.change('local', { popupFilters: { newValue: { search: 'cat', regex: false, minW: 120, includeImg: false } } });
  assert.equal(rig.byId('f-minw').value, 120);
  assert.equal(rig.byId('f-search').value, 'cat');
  assert.equal(rig.byId('f-img').checked, false);
});
