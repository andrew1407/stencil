// Print sheet: the whole picture, borderless, blank with no picture, and the
// beforeprint/afterprint listeners back to none after teardown.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { printSize, buildSheet, wirePrint, SHEET_ID } from '../../../js/ui/bindings/print.js';

test('the whole picture prints, at the finer of its own and the overlay\'s density', () => {
  assert.deepEqual(printSize(1122, 1587, 202), { w: 1122, h: 1587 });
  assert.deepEqual(printSize(400, 200, 800), { w: 800, h: 400 });
});

test('a huge picture caps the sheet and no picture gives no sheet', () => {
  const r = printSize(20000, 10000, 20000);
  assert.deepEqual([r.w, r.h], [8192, 4096]);
  assert.equal(printSize(0, 0), null);
});

const fakeCanvas = (w, h) => ({ width: w, height: h });
const fakeWorld = (hasImage) => {
  const listeners = new Map(), body = [], draws = [];
  const nodes = {
    canvas: fakeCanvas(400, 200),
    'canvas-overlay': fakeCanvas(800, 400),
  };
  const add = (list) => ({ appendChild: (n) => { list.push(n); n.remove = () => list.splice(list.indexOf(n), 1); } });
  const doc = {
    body: add(body),
    getElementById: (id) => body.find((n) => n.id === id) ?? nodes[id] ?? null,
    createElement: () => ({ getContext: () => ({ drawImage: (...a) => draws.push(a) }) }),
  };
  const win = {
    addEventListener: (t, f) => listeners.set(t, [...(listeners.get(t) ?? []), f]),
    removeEventListener: (t, f) => listeners.set(t, (listeners.get(t) ?? []).filter((g) => g !== f)),
    fire: (t) => (listeners.get(t) ?? []).forEach((f) => f()),
    count: () => [...listeners.values()].reduce((n, l) => n + l.length, 0),
  };
  return { app: { image: hasImage ? {} : null }, doc, win, body, draws };
};

test('beforeprint adds one sheet of picture and lines, afterprint and teardown take it away', () => {
  const { app, doc, win, body, draws } = fakeWorld(true);
  const off = wirePrint(app, win, doc);
  win.fire('beforeprint');
  win.fire('beforeprint');
  assert.equal(body.length, 1, 'a second print replaces the sheet');
  assert.equal(body[0].id, SHEET_ID);
  assert.deepEqual([body[0].width, body[0].height], [800, 400], 'at the overlay\'s finer density');
  assert.deepEqual(draws.at(-1).slice(1), [0, 0, 800, 400]);
  win.fire('afterprint');
  assert.equal(body.length, 0);
  win.fire('beforeprint');
  off();
  assert.equal(body.length, 0);
  assert.equal(win.count(), 0, 'every listener removed');
});

test('with no picture nothing is added, so the page prints blank', () => {
  const { app, doc, win, body } = fakeWorld(false);
  const off = wirePrint(app, win, doc);
  win.fire('beforeprint');
  assert.equal(body.length, 0);
  off();
});

test('the sheet is handed over as one finished bitmap where OffscreenCanvas is there', () => {
  const { app, doc, draws } = fakeWorld(true);
  const shown = [];
  doc.createElement = () => ({ getContext: (kind) => (kind === 'bitmaprenderer' ? { transferFromImageBitmap: (b) => shown.push(b) } : null) });
  class Offscreen {
    constructor(w, h) { this.size = [w, h]; }
    getContext() { return { drawImage: (...a) => draws.push(a) }; }
    transferToImageBitmap() { return { bitmap: this.size }; }
  }
  const built = buildSheet(app, doc, Offscreen);
  assert.equal(built.sheet.id, SHEET_ID);
  assert.deepEqual(shown, [{ bitmap: [800, 400] }]);
  assert.equal(draws.length, 2, 'picture, then lines');
});
