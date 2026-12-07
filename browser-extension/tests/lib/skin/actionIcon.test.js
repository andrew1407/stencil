// The toolbar under a session skin: a page rasterizes the skin's mark and stores it (lib/skin/actionIcon.js), and the
// service worker paints the stored mark ahead of its accent badge (lib/control/actionIcon.js).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { SKIN_ICON_KEY, SKIN_ICON_SIZES, syncSkinActionIcon } from '../../../src/lib/skin/actionIcon.js';
import { applyAccentActionIcon, watchAccentActionIcon } from '../../../src/lib/control/actionIcon.js';
import { installChromeStub } from '../../helpers/chromeStub.js';
import { installDom } from '../../helpers/domStub.js';

// A document whose <img> decodes after `delayMs` and whose canvases answer a data URL naming their size.
const fakeDoc = ({ delayMs = 0, fail = false } = {}) => {
  const imgs = [];
  return {
    imgs,
    createElement: (tag) => {
      if (tag === 'img') {
        const img = { src: '', decode: () => new Promise((ok, no) => setTimeout(() => (fail ? no(new Error('bad svg')) : ok()), delayMs)) };
        imgs.push(img);
        return img;
      }
      const c = { width: 0, height: 0, drawn: [] };
      c.getContext = () => ({ drawImage: (src, ...box) => c.drawn.push([src, ...box]) });
      c.toDataURL = () => `data:image/png;base64,${Buffer.from(`png${c.width}`).toString('base64')}`;
      return c;
    },
  };
};

test('a skin on: its mark is rasterized at every toolbar size and stored for the worker', async () => {
  const chrome = installChromeStub();
  try {
    const doc = fakeDoc();
    await syncSkinActionIcon(doc, '<svg id="mark"/>');
    assert.match(decodeURIComponent(doc.imgs[0].src), /^data:image\/svg\+xml,<svg id="mark"\/>$/);
    const stored = chrome.peek()[SKIN_ICON_KEY];
    assert.deepEqual(Object.keys(stored).map(Number), [...SKIN_ICON_SIZES]);
    for (const size of SKIN_ICON_SIZES) assert.equal(atob(stored[size].split(',')[1]), `png${size}`);
  } finally { chrome.restore(); }
});

test('a skin off takes the mark away; the newest call wins over a decode still running', async () => {
  const chrome = installChromeStub({ local: { [SKIN_ICON_KEY]: { 16: 'x' } } });
  try {
    const slow = syncSkinActionIcon(fakeDoc({ delayMs: 5 }), '<svg/>');
    await syncSkinActionIcon(fakeDoc(), null);
    await slow;
    assert.equal(chrome.peek()[SKIN_ICON_KEY], undefined, 'the off stands; the stale mark is never stored');
  } finally { chrome.restore(); }
});

test('without chrome.storage nothing happens; an undecodable mark warns and stores nothing', async () => {
  await syncSkinActionIcon(fakeDoc(), '<svg/>');
  const chrome = installChromeStub();
  const warn = console.warn, warned = [];
  console.warn = (...a) => warned.push(a);
  try {
    await syncSkinActionIcon(fakeDoc({ fail: true }), '<svg/>');
  } finally { console.warn = warn; chrome.restore(); }
  assert.equal(warned.length, 1);
  assert.equal(chrome.peek()[SKIN_ICON_KEY], undefined);
});

// The worker: a stored mark is decoded (every bitmap closed) and painted; no badge is drawn under it.
test('the worker paints the stored skin mark instead of the accent badge', async () => {
  const png = (n) => `data:image/png;base64,${Buffer.from(`png${n}`).toString('base64')}`;
  const chrome = installChromeStub({ local: { [SKIN_ICON_KEY]: { 16: png(16), 32: png(32), 48: png(48) } } });
  const icons = [], bitmaps = [], strokes = [];
  globalThis.chrome.action = { setIcon: async (a) => { icons.push(a); } };
  class Canvas {
    constructor(w, h) { this.width = w; this.height = h; }
    getContext() {
      return { drawImage: () => {}, getImageData: (x, y, w, h) => ({ width: w, height: h }), stroke: () => strokes.push(1),
        beginPath: () => {}, roundRect: () => {}, fill: () => {}, clearRect: () => {} };
    }
  }
  const createImageBitmap = async (blob) => {
    const bmp = { text: await blob.text(), closed: false, close() { this.closed = true; } };
    bitmaps.push(bmp);
    return bmp;
  };
  const restore = installDom({ OffscreenCanvas: Canvas, createImageBitmap });
  try {
    await applyAccentActionIcon();
  } finally { restore(); chrome.restore(); }
  assert.equal(icons.length, 1);
  assert.deepEqual(Object.keys(icons[0].imageData), ['16', '32', '48']);
  assert.deepEqual(bitmaps.map((b) => b.text), ['png16', 'png32', 'png48'], 'each size decoded from its own PNG');
  assert.ok(bitmaps.every((b) => b.closed), 'every bitmap closed');
  assert.equal(strokes.length, 0, 'no badge drawn under a skin');
});

test('the worker repaints when a page stores or removes the skin mark', async () => {
  const chrome = installChromeStub();
  const painted = [];
  globalThis.chrome.action = { setIcon: async (a) => painted.push(a) };
  const restore = installDom({ OffscreenCanvas: class { getContext() { return new Proxy({}, { get: () => () => ({}) }); } } });
  try {
    watchAccentActionIcon();
    const [listener] = chrome.changedListeners;
    listener({ [SKIN_ICON_KEY]: { newValue: undefined } }, 'local');
    await new Promise((r) => setTimeout(r, 0));
    assert.equal(painted.length, 1);
  } finally { restore(); chrome.restore(); }
});

test('two applies in flight paint once: the newer wins', async () => {
  const chrome = installChromeStub();
  const painted = [];
  globalThis.chrome.action = { setIcon: async (a) => painted.push(a) };
  const restore = installDom({ OffscreenCanvas: class { getContext() { return new Proxy({}, { get: () => () => ({}) }); } } });
  try {
    await Promise.all([applyAccentActionIcon(), applyAccentActionIcon()]);
  } finally { restore(); chrome.restore(); }
  assert.equal(painted.length, 1);
});
