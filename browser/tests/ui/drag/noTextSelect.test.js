// No text selection starts from a drag (js/ui/drag/iconDrag.js wireIconDrag): a press on a list row,
// swatch or cell refuses `selectstart` until its release, a drag clears what was selected and refuses
// it to its end, and a text field keeps its own selection until it is dragged.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';

const doc = installDom();
const win = createStubElement('window');
globalThis.window = win;
let cleared = 0;
win.getSelection = () => ({ removeAllRanges: () => { cleared += 1; } });
doc.elementFromPoint = () => null;
const { wireIconDrag } = await import('../../../js/ui/drag/iconDrag.js');

const RECT = { left: 100, top: 10, right: 128, bottom: 38, width: 28, height: 28 };
const pointer = (x, y) => ({ pointerId: 1, isPrimary: true, button: 0, pointerType: 'mouse', clientX: x, clientY: y });
const selectStart = () => {
  let prevented = false;
  win.dispatch('selectstart', { preventDefault: () => { prevented = true; }, stopImmediatePropagation() {} });
  return prevented;
};
const wired = (tag) => {
  const el = createStubElement(tag, { getBoundingClientRect: () => RECT, setPointerCapture() {} });
  wireIconDrag(el, { ghost: false });
  return el;
};

test('a press on a row refuses a text selection until its release, dragged or not', () => {
  for (const moveTo of [113, 300]) {
    const el = wired('li');
    assert.equal(selectStart(), false, 'before the press the page selects as ever');
    el.dispatch('pointerdown', pointer(110, 20));
    assert.equal(selectStart(), true);
    win.dispatch('pointermove', pointer(moveTo, 22));
    assert.equal(selectStart(), true);
    win.dispatch('pointerup', pointer(moveTo, 22));
    assert.equal(selectStart(), false, 'released: nothing is left refusing');
  }
});

test('a drag clears the selection the press began', () => {
  const el = wired('td');
  const was = cleared;
  el.dispatch('pointerdown', pointer(110, 20));
  win.dispatch('pointermove', pointer(300, 300));
  assert.equal(cleared, was + 1);
  win.dispatch('pointerup', pointer(300, 300));
});

test('a number field selects its text on a press, and refuses only once it drags', () => {
  const el = wired('input');
  el.selectionEnd = 2;
  el.setSelectionRange = (a, b) => { el.range = [a, b]; };
  el.dispatch('pointerdown', pointer(110, 20));
  assert.equal(selectStart(), false);
  win.dispatch('pointermove', pointer(300, 300));
  assert.deepEqual(el.range, [2, 2], 'the field\'s selection collapses');
  assert.equal(selectStart(), true);
  win.dispatch('pointerup', pointer(300, 300));
  assert.equal(selectStart(), false);
});
