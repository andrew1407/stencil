// background/ctxActions.js — what a context-menu click does once the worker routes it: which
// handler takes which item, what a pin item stores, what the Preview submenu may open, and that
// a video's media file never stands in for its picture.
import { test, before, beforeEach, afterEach } from 'node:test';
import assert from 'node:assert/strict';
import { installChromeStub } from '../helpers/chromeStub.js';
import { MENU } from '../../src/lib/menu/contextMenu.js';
import { PINS_KEY } from '../../src/lib/prefs/pins.js';

const PNG = 'data:image/png;base64,iVBORw0KGgo=';
const TAB = { id: 7, windowId: 2, url: 'https://shop.example/gallery?page=2' };
let stub, tabs, windows, injected, recordProbe, resolveClickHandler, tabId = 100;
const click = (info, tab = TAB) => resolveClickHandler(info)(info, tab, tab?.id);
const quiet = async (fn) => {
  const { warn, error } = console;
  console.warn = console.error = () => {};
  try { return await fn(); } finally { Object.assign(console, { warn, error }); }
};

// The worker's modules listen at import, so they load under a first stub.
before(async () => {
  const boot = installChromeStub();
  globalThis.chrome.tabs = { onRemoved: { addListener() {} } };
  ({ recordProbe } = await import('../../src/background/tabState.js'));
  ({ resolveClickHandler } = await import('../../src/background/ctxActions.js'));
  boot.restore();
});
beforeEach(() => {
  stub = installChromeStub();
  tabs = []; windows = []; injected = [];
  globalThis.chrome.tabs = { create: async (o) => { tabs.push(o); return { id: 50 }; }, query: async () => [] };
  globalThis.chrome.windows = { create: async (o) => { windows.push(o); } };
  globalThis.chrome.scripting = { executeScript: async (call) => { injected.push(call); return [{ result: null }]; } };
  TAB.id = tabId++;   // the worker keeps probe state per tab for its whole life
});
afterEach(() => stub.restore());

test('the toolbar items open a bare editor: a tab, or an incognito window', async () => {
  await click({ menuItemId: MENU.ACTION_OPEN });
  await click({ menuItemId: MENU.ACTION_OPEN_INCOGNITO });
  assert.equal(tabs.length, 1);
  assert.match(tabs[0].url, /^https?:\/\//);
  assert.deepEqual(windows, [{ url: tabs[0].url, incognito: true }]);
});

test('a pin item toggles the pin of what the item names, under the tab\'s own site', async () => {
  const pins = () => (stub.peek()[PINS_KEY] || []).map((p) => [p.site, p.source, p.kind]);
  await click({ menuItemId: MENU.PIN, srcUrl: 'https://cdn.example/a.png' });
  assert.deepEqual(pins(), [['https://shop.example', 'https://cdn.example/a.png', 'image']]);
  await click({ menuItemId: MENU.PIN, srcUrl: 'https://cdn.example/a.png' });
  assert.deepEqual(pins(), [], 'the second click unpins');
  recordProbe(TAB.id, { target: { url: 'https://cdn.example/bg.jpg' }, poster: 'https://cdn.example/poster.jpg' });
  await click({ menuItemId: MENU.BG_PIN });
  await click({ menuItemId: MENU.FRAME_PIN });
  assert.deepEqual(pins().map(([, source, kind]) => [source, kind]).sort(),
    [['https://cdn.example/bg.jpg', 'background'], ['https://cdn.example/poster.jpg', 'video']]);
  const before = pins().length;
  recordProbe(TAB.id, {});
  await click({ menuItemId: MENU.BG_PIN });
  assert.equal(pins().length, before, 'nothing under the pointer, nothing pinned');
});

test('Preview acts on the poster the probe saw, and on nothing when there is none', async () => {
  await click({ menuItemId: MENU.PREVIEW_TAB });
  assert.deepEqual(tabs, []);
  recordProbe(TAB.id, { poster: 'https://cdn.example/poster.jpg' });
  await click({ menuItemId: MENU.PREVIEW_TAB, srcUrl: 'https://cdn.example/movie.mp4' });
  assert.deepEqual(tabs, [{ url: 'https://cdn.example/poster.jpg' }], 'the poster, never the media file');
});

// The poster is an attribute the page wrote; an extension may open addresses a page may not.
test('a poster that is no web address or inline image is never opened as a tab', async () => {
  for (const poster of ['file:///etc/passwd', 'chrome://settings/', 'javascript:alert(1)', 'data:text/html,<script>1</script>',
    'chrome-extension://stencil-ext/src/options/options.html', 'view-source:https://a.example/']) {
    recordProbe(TAB.id, { poster });
    await click({ menuItemId: MENU.PREVIEW_TAB });
  }
  assert.deepEqual(tabs, []);
  recordProbe(TAB.id, { poster: PNG });
  await click({ menuItemId: MENU.PREVIEW_TAB });
  assert.deepEqual(tabs, [{ url: PNG }]);
});

test('an image click hands the editor the picture inline, with the page it came from', async () => {
  await click({ menuItemId: MENU.OPEN, srcUrl: PNG, mediaType: 'image' });
  assert.equal(tabs.length, 1);
  const payload = JSON.parse(decodeURIComponent(tabs[0].url.slice(tabs[0].url.indexOf('#stencil=') + 9)));
  assert.equal(payload.dataUrl, PNG);
  assert.equal(payload.resource, TAB.url);
});

test('a video with no readable frame and no poster opens nothing; its media file is never the picture', async () => {
  await quiet(() => click({ menuItemId: MENU.FRAME_OPEN, mediaType: 'video', srcUrl: 'https://cdn.example/movie.mp4', frameId: 0 }));
  assert.ok(injected.length > 0, 'the frame was asked of the page');
  assert.deepEqual(tabs, []);
  recordProbe(TAB.id, { video: { frameId: 0, point: null, rect: null, dpr: 1, posterShown: true }, poster: PNG });
  await click({ menuItemId: MENU.FRAME_OPEN, mediaType: 'video', srcUrl: 'https://cdn.example/movie.mp4', frameId: 0 });
  assert.equal(tabs.length, 1, 'the poster it shows stands in');
  const payload = JSON.parse(decodeURIComponent(tabs[0].url.slice(tabs[0].url.indexOf('#stencil=') + 9)));
  assert.equal(payload.dataUrl, PNG);
  assert.ok(!tabs[0].url.includes('movie.mp4'), 'the media file rides nowhere in the hand-off');
});

test('the desktop item opens the scheme\'s link with the picture inline, and nothing with the scheme off', async () => {
  await click({ menuItemId: MENU.DESKTOP, srcUrl: PNG, mediaType: 'image' });
  assert.deepEqual(tabs, [{ url: `stencil://open?src=${encodeURIComponent(PNG)}` }]);
  await chrome.storage.sync.set({ desktopScheme: '' });
  await click({ menuItemId: MENU.DESKTOP, srcUrl: PNG, mediaType: 'image' });
  assert.equal(tabs.length, 1);
});
