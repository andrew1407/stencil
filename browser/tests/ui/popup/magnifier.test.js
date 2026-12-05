// The hover magnifiers (js/ui/popup/magnifier.js): holding Alt re-places the doubled preview inside the window at
// once, with no mouse move — a project row's near the cursor, a chat thumbnail's measured at its full size, not
// squeezed by the spot it sat at, so it keeps its 8px margin on all four sides.
import { test } from 'node:test';
import assert from 'node:assert/strict';

const listeners = {};
const on = (map) => (type, fn) => { (map[type] ||= []).push(fn); };
const fire = (map, type, e = {}) => { for (const fn of map[type] || []) fn(e); };

// A project row's zoom box: its size is its picture's plus the frame.
const zoomEl = (tag) => {
  const el = {
    tag, style: {}, children: [], ev: {}, className: '',
    classList: { toggle() {}, add() {}, remove() {}, contains: () => false },
    addEventListener(t, fn) { on(el.ev)(t, fn); },
    appendChild(c) { el.children.push(c); return c; },
    set innerHTML(_) { el.img = zoomEl('img'); },
    querySelector() { return el.img; },
    getBoundingClientRect() {
      const w = parseFloat(el.img?.style.width) || 0;
      const h = parseFloat(el.img?.style.height) || 0;
      return { left: 0, top: 0, width: w + 12, height: h + 12, right: w + 12, bottom: h + 12 };
    },
  };
  return el;
};

// A chat preview: a fixed auto-width box shrinks to the room right of its `left`, as a browser lays it out.
const chatEl = (tag) => {
  const el = {
    tag, style: {}, children: [], ev: {}, complete: true, classes: new Set(),
    addEventListener(t, fn) { on(el.ev)(t, fn); },
    appendChild(c) { el.children.push(c); return c; },
    remove() { el.removed = true; },
    classList: {
      add: (...cs) => cs.forEach((c) => el.classes.add(c)),
      remove: (...cs) => cs.forEach((c) => el.classes.delete(c)),
      contains: (c) => el.classes.has(c),
      toggle: (c, v) => (v ? el.classes.add(c) : el.classes.delete(c)),
    },
    getBoundingClientRect() {
      if (el.rect) return el.rect;
      const full = el.classes.has('chat-thumb-preview-xl') ? 295 : 234;
      const height = el.classes.has('chat-thumb-preview-xl') ? 473 : 269;
      const left = parseFloat(el.style.left) || 0;
      const top = parseFloat(el.style.top) || 0;
      const width = Math.min(full, window.innerWidth - left);
      return { left, top, width, height, right: left + width, bottom: top + height };
    },
  };
  return el;
};

let makeEl = zoomEl;
globalThis.window = {
  innerWidth: 1200, innerHeight: 800,
  addEventListener: on(listeners), removeEventListener() {}, matchMedia: () => ({ matches: true }),
};
globalThis.document = {
  body: zoomEl('body'), documentElement: zoomEl('html'),
  createElement: (tag) => makeEl(tag), addEventListener() {}, removeEventListener() {},
};
globalThis.matchMedia = () => ({ matches: true });   // reduced motion: no dust

const { createThumbZoom, wireThumbPreview } = await import('../../../js/ui/popup/magnifier.js');

test('a project row: Alt keeps the resized preview inside all four window edges without a mouse move', () => {
  Object.assign(window, { innerWidth: 1200, innerHeight: 800 });
  makeEl = zoomEl;
  document.body.children.length = 0;
  const { enableThumbZoom } = createThumbZoom();
  const thumb = zoomEl('div');
  thumb.img = Object.assign(zoomEl('img'), { src: 'blob:x', naturalWidth: 2000, naturalHeight: 1500 });
  thumb.getBoundingClientRect = () => ({ left: 20, top: 760, right: 60, bottom: 790, width: 40, height: 30 });
  enableThumbZoom(thumb);
  const zoom = () => document.body.children[0];
  const inside = () => {
    const r = zoom().getBoundingClientRect();
    const left = parseFloat(zoom().style.left);
    const top = parseFloat(zoom().style.top);
    assert.ok(left >= 8 && top >= 8, `top-left ${left},${top}`);
    assert.ok(left + r.width <= 1200 - 8 && top + r.height <= 800 - 8, `bottom-right ${left + r.width},${top + r.height}`);
  };
  for (const [x, y] of [[40, 780], [1180, 780], [1180, 20], [40, 20]]) {
    fire(thumb.ev, 'mouseenter', { clientX: x, clientY: y, altKey: false });
    inside();
    const smallTop = parseFloat(zoom().style.top);
    fire(listeners, 'keydown', { key: 'Alt' });
    inside();
    if (y > 400) assert.ok(parseFloat(zoom().style.top) < smallTop, 'the doubled box moved up');
    fire(listeners, 'keyup', { key: 'Alt' });
    inside();
    fire(thumb.ev, 'mouseleave', {});
  }
});

test('a chat thumbnail: the Alt-doubled preview keeps an 8px margin at every corner', () => {
  const [VW, VH] = [400, 600];
  Object.assign(window, { innerWidth: VW, innerHeight: VH });
  makeEl = chatEl;
  for (const [x, y] of [[356, 556], [4, 556], [356, 4], [4, 4], [180, 280]]) {
    const thumb = chatEl('img');
    thumb.rect = { left: x, top: y, right: x + 40, bottom: y + 40, width: 40, height: 40 };
    wireThumbPreview(thumb, 'a-long-caption.png');
    fire(thumb.ev, 'mouseenter', { altKey: false });
    const box = document.body.children.at(-1);
    for (const alt of [true, false]) {
      fire(listeners, alt ? 'keydown' : 'keyup', { key: 'Alt' });
      const r = box.getBoundingClientRect();
      assert.equal(r.width, alt ? 295 : 234, `full width at ${x},${y} alt=${alt}`);
      assert.ok(r.left >= 8 && r.top >= 8, `top-left ${r.left},${r.top}`);
      assert.ok(r.right <= VW - 8 && r.bottom <= VH - 8, `bottom-right ${r.right},${r.bottom}`);
    }
    fire(thumb.ev, 'mouseleave');
  }
});
