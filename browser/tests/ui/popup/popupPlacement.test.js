// The popup primitive (js/ui/popup/place.js, dismiss.js): where the row menus and the context menu stand, and the
// outside press, scroll and blur that close a row menu, wired a tick after the open and all given back on close.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { flipAt, underAnchor, clampAt, placePopup } from '../../../js/ui/popup/place.js';
import { dismissOn } from '../../../js/ui/popup/dismiss.js';

const VIEW = { width: 1000, height: 700 };
const SIZE = { width: 200, height: 150 };

test('flipAt stands at the point, flipping past the right or the foot, never nearer the corner than 8px', () => {
  assert.deepEqual(flipAt({ x: 100, y: 100 }, SIZE, VIEW), { left: 100, top: 100 });
  assert.deepEqual(flipAt({ x: 900, y: 600 }, SIZE, VIEW), { left: 700, top: 450 }, 'flipped left and up');
  assert.deepEqual(flipAt({ x: 150, y: 120 }, { width: 900, height: 650 }, VIEW), { left: 8, top: 8 });
});

test('underAnchor hangs its right edge under the anchor, above it where the foot has no room', () => {
  const anchor = { right: 500, bottom: 100, top: 80 };
  assert.deepEqual(underAnchor(anchor, SIZE, VIEW), { left: 300, top: 106 });
  assert.deepEqual(underAnchor({ right: 500, bottom: 620, top: 600 }, SIZE, VIEW), { left: 300, top: 444 });
  assert.deepEqual(underAnchor({ right: 50, bottom: 20, top: 0 }, SIZE, VIEW), { left: 8, top: 26 });
});

test('clampAt pushes the context menu inside: 4px off the top-left, 6px off the right and the foot', () => {
  assert.deepEqual(clampAt({ x: 100, y: 100 }, SIZE, VIEW), { left: 100, top: 100 });
  assert.deepEqual(clampAt({ x: 950, y: 690 }, SIZE, VIEW), { left: 794, top: 544 });
  assert.deepEqual(clampAt({ x: -5, y: -5 }, SIZE, VIEW), { left: 4, top: 4 });
});

test('placePopup measures the box and the window and writes the place in px', (t) => {
  const doc = installDom({}, { window: { innerWidth: 1000, innerHeight: 700 } });
  t.after(doc.restore);
  const el = createStubElement('div', { offsetWidth: 200, offsetHeight: 150 });
  const box = placePopup(el, (size, view) => flipAt({ x: 900, y: 10 }, size, view));
  assert.deepEqual([el.style.left, el.style.top], ['700px', '10px']);
  assert.deepEqual(box, { left: 700, top: 10, width: 200, height: 150 });
});

const listenerCount = (...targets) => targets.reduce((n, t) => n + Object.values(t.listeners).reduce((m, a) => m + a.length, 0), 0);

test('dismissOn arms a tick late, closes on a press outside only, and gives every listener back', (t) => {
  const win = createStubElement('window');
  const doc = installDom({}, { window: win });
  t.after(doc.restore);
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const menu = createStubElement('div');
  let closed = 0;
  const off = dismissOn({ close: () => { closed++; }, inside: (target) => target === menu, scroll: true, blur: true });
  assert.equal(listenerCount(doc, win), 0, 'the opening press is not heard');
  t.mock.timers.tick(0);
  assert.equal(listenerCount(doc, win), 3);
  doc.dispatch('pointerdown', { target: menu });
  assert.equal(closed, 0, 'a press on the popup keeps it');
  doc.dispatch('pointerdown', { target: doc.body });
  win.dispatch('scroll');
  win.dispatch('blur');
  assert.equal(closed, 3);
  off();
  assert.equal(listenerCount(doc, win), 0, 'back to none');
});

test('dismissOn closed before its tick wires nothing; mousedown and no scroll or blur when asked so', (t) => {
  const win = createStubElement('window');
  const doc = installDom({}, { window: win });
  t.after(doc.restore);
  t.mock.timers.enable({ apis: ['setTimeout'] });
  dismissOn({ close() {}, inside: () => false })();
  t.mock.timers.tick(0);
  assert.equal(listenerCount(doc, win), 0);
  const off = dismissOn({ close() {}, inside: () => false, press: 'mousedown', defer: false });
  assert.deepEqual(Object.keys(doc.listeners).filter((k) => doc.listeners[k].length), ['mousedown']);
  assert.equal(listenerCount(win), 0);
  off();
  assert.equal(listenerCount(doc), 0);
});
