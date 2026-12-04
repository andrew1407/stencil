// src/lib/highlight/hoverPreview.js's Alt: held as the row is entered, or pressed and released over a shown
// card, it doubles the card (PREVIEW_XL_CLASS); losing focus drops it; dispose() takes its window listeners back.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createHoverPreview, PREVIEW_XL_CLASS } from '../../../src/lib/highlight/hoverPreview.js';

const tick = (ms = 5) => new Promise((r) => setTimeout(r, ms));

const listeners = () => {
  const on = {};
  return {
    on,
    addEventListener: (t, fn) => { (on[t] ||= new Set()).add(fn); },
    removeEventListener: (t, fn) => { on[t]?.delete(fn); },
    fire: (t, e = {}) => { for (const fn of on[t] || []) fn(e); },
    count: () => Object.values(on).reduce((n, s) => n + s.size, 0),
  };
};
const classes = () => {
  const set = new Set();
  return { set, toggle: (c, on) => (on ? set.add(c) : set.delete(c)), contains: (c) => set.has(c), add: (c) => set.add(c), remove: (c) => set.delete(c) };
};
const stubEl = (extra = {}) => {
  const el = {
    hidden: true, style: { setProperty() {}, removeProperty() {} }, offsetWidth: 100, offsetHeight: 100, classList: classes(), handlers: {},
    getBoundingClientRect: () => ({ left: 10, right: 60, top: 50, width: 50, height: 20 }),
    addEventListener: (t, fn) => { (el.handlers[t] ||= []).push(fn); },
    fire: async (t, e) => { for (const fn of el.handlers[t] || []) await fn(e); },
    ...extra,
  };
  return el;
};

const build = () => {
  const win = { innerWidth: 400, innerHeight: 600, ...listeners() };
  const previewEl = stubEl();
  const previewImg = stubEl({ src: '', naturalWidth: 300, naturalHeight: 300, decode: async () => {},
    getBoundingClientRect: () => ({ width: 100, height: 100 }) });
  const hp = createHoverPreview({
    previewEl, previewImg, thumbPx: 48, win, debounceMs: 0,
    fetchDataUrl: async (src) => `data:${src}`, getSrc: (image) => image.src,
  });
  return { win, previewEl, hp };
};
const isXl = (el) => el.classList.contains(PREVIEW_XL_CLASS);

test('Alt held as the row is entered shows the doubled card', async () => {
  const { previewEl, hp } = build();
  const row = stubEl();
  hp.bind(row, { src: 'http://x/a.png', w: 0, h: 0 });
  await row.fire('mouseenter', { altKey: true });
  await tick();
  assert.equal(previewEl.hidden, false);
  assert.ok(isXl(previewEl));
});

test('Alt pressed and released over a shown card doubles it and gives it back; blur drops it', async () => {
  const { win, previewEl, hp } = build();
  const row = stubEl();
  hp.bind(row, { src: 'http://x/a.png', w: 0, h: 0 });
  await row.fire('mouseenter', { altKey: false });
  await tick();
  assert.ok(!isXl(previewEl));
  win.fire('keydown', { key: 'Alt' });
  assert.ok(isXl(previewEl));
  win.fire('keyup', { key: 'Alt' });
  assert.ok(!isXl(previewEl));
  win.fire('keydown', { key: 'Alt' });
  win.fire('blur');
  assert.ok(!isXl(previewEl), 'a lost keyup never leaves it stuck doubled');
});

test('dispose() removes every window listener it added', () => {
  const { win, hp } = build();
  assert.equal(win.count(), 3);
  hp.dispose();
  assert.equal(win.count(), 0);
});
