// Escape cancels a Shift+drag zoom band with Shift still held, ahead of every other listener; in
// fullscreen a selection drops before the mode, whichever listener hears the press first.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { wireEscapeFirst, dropSelectionOnEscape } from '../../../../js/ui/bindings/keys/escapeFirst.js';
import { installGestureFlags } from '../../../../js/core/pointer/gesture.js';

class Rig { gesture = 'none'; }
installGestureFlags(Rig.prototype);

const fakeWindow = () => {
  const on = new Map();
  const slot = (type, capture = true) => `${type}:${!!capture}`;
  const listeners = (key) => on.get(key) ?? [];
  return {
    addEventListener: (type, fn, capture) => on.set(slot(type, capture), [...listeners(slot(type, capture)), fn]),
    removeEventListener: (type, fn, capture) =>
      on.set(slot(type, capture), listeners(slot(type, capture)).filter((f) => f !== fn)),
    fire(type, e) { for (const fn of listeners(slot(type))) fn(e); },
    count: (type) => listeners(slot(type)).length,
  };
};

const keyEvent = (key, shiftKey = false) => {
  const e = { key, shiftKey, stopped: false, prevented: false };
  e.stopPropagation = () => { e.stopped = true; };
  e.preventDefault = () => { e.prevented = true; };
  return e;
};

const bandApp = () => {
  const app = new Rig();
  let hidden = 0;
  app.canvas = { style: { cursor: '' } };
  app.zoomPan = { hideZoomRectOverlay: () => { hidden += 1; } };
  app.isZoomRectDragging = true;
  app.zoomRectStart = app.zoomRectEnd = { imgX: 1, imgY: 1, cssX: 1, cssY: 1 };
  return { app, hidden: () => hidden };
};

test('Shift+Escape cancels the zoom band in flight and nobody else hears it', () => {
  const win = fakeWindow();
  const { app, hidden } = bandApp();
  const off = wireEscapeFirst(app, win);
  const e = keyEvent('Escape', true);
  win.fire('keydown', e);
  assert.equal(app.gesture, 'none');
  assert.equal(app.zoomRectStart, null);
  assert.equal(app.zoomRectEnd, null);
  assert.equal(hidden(), 1, 'the band overlay goes');
  assert.ok(e.stopped && e.prevented, 'the press stops here');
  assert.equal(app.canvas.style.cursor, 'zoom-in', 'Shift still down: the zoom cursor stays');
  off();
  assert.equal(win.count('keydown'), 0, 'the unwire takes the listener');
});

test('Escape with no band, or another key over a band, travels on', () => {
  const win = fakeWindow();
  const { app } = bandApp();
  wireEscapeFirst(app, win);
  const other = keyEvent('a', true);
  win.fire('keydown', other);
  assert.equal(app.gesture, 'zoomRect', 'another key leaves the band');
  app.isZoomRectDragging = false;
  const esc = keyEvent('Escape');
  win.fire('keydown', esc);
  assert.equal(esc.stopped, false);
});

const selectionApp = (selectedLineIdx) => {
  let deselects = 0;
  const app = { lines: [{}, {}], selectedLines: [], selectedLineIdx, coordLineIdx: -1,
    deselectLine() { deselects += 1; this.selectedLineIdx = -1; this.selectedLines = []; } };
  return { app, deselects: () => deselects };
};

test('a press drops the selection once, and still says so to the next listener', () => {
  const { app, deselects } = selectionApp(1);
  const e = keyEvent('Escape');
  assert.equal(dropSelectionOnEscape(app, e), true);
  assert.equal(dropSelectionOnEscape(app, e), true, 'the fullscreen layer after the hotkey: stays up');
  assert.equal(deselects(), 1);
  assert.equal(dropSelectionOnEscape(app, keyEvent('Escape')), false, 'the next press finds nothing: the mode may go');
});

test('nothing selected: nothing dropped, and no event needed', () => {
  const { app, deselects } = selectionApp(-1);
  assert.equal(dropSelectionOnEscape(app), false);
  assert.equal(deselects(), 0);
  app.coordLineIdx = 0;
  assert.equal(dropSelectionOnEscape(app), true, 'a line open in the points panel counts');
});
