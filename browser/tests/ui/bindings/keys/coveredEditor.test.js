// The editor's keys under a window (js/ui/bindings/keys/keyboard.js over modal/registry.js editorCovered):
// Delete/Backspace and the edit hotkeys act on the canvas only while no full window covers it.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installDom } from '../../../helpers/dom.js';

const doc = installDom({}, { window: { addEventListener() {} } });
const { wireKeyboard } = await import('../../../../js/ui/bindings/keys/keyboard.js');
const { modalShells, editorCovered, anyPopoverOpen } = await import('../../../../js/ui/modal/registry.js');

const shell = (over = {}) => ({ isOpen: () => true, isPopover: () => false, contains: () => false, aside: false, ...over });
const app = {
  lines: [{ points: [{ x: 0, y: 0 }, { x: 9, y: 9 }] }], selectedLines: [], selectedLineIdx: 0,
  isDrawing: false, compareReadOnly: () => false, renderer: { redraw() {} }, hideSelectionPanels() {},
  saveHistory() {}, tooltip: { refresh() {} }, coordLineIdx: -1, coordTable: { update() {} },
};
wireKeyboard(app);
const press = (key) => {
  let prevented = false;
  doc.dispatch('keydown', { key, code: key, altKey: false, shiftKey: false, ctrlKey: false, metaKey: false,
    target: doc.body, preventDefault() { prevented = true; } });
  return prevented;
};

test('a full window up: Delete leaves the selected line behind it alone', () => {
  const up = shell();
  modalShells.add(up);
  try {
    assert.equal(editorCovered(null), true);
    press('Delete');
    press('Backspace');
    assert.equal(app.lines.length, 1, 'the line behind the window survives');
  } finally { modalShells.delete(up); }
});

test('the console beside the editor and a popover do not cover it; a key typed inside either does', () => {
  const inside = {};
  const aside = shell({ aside: true, contains: (el) => el === inside });
  const pop = shell({ isPopover: () => true });
  modalShells.add(aside).add(pop);
  try {
    assert.equal(editorCovered(doc.body), false);
    assert.equal(editorCovered(inside), true);
  } finally { modalShells.delete(aside); modalShells.delete(pop); }
});

test('no window: Delete removes the selected line', () => {
  assert.equal(press('Delete'), true);
  assert.equal(app.lines.length, 0);
});

test('anyPopoverOpen answers from the shells: a full window is not one, a popover is', () => {
  const full = shell();
  const pop = shell({ isPopover: () => true });
  modalShells.add(full);
  try {
    assert.equal(anyPopoverOpen(), false);
    modalShells.add(pop);
    assert.equal(anyPopoverOpen(), true);
  } finally { modalShells.delete(full); modalShells.delete(pop); }
  assert.equal(anyPopoverOpen(), false);
});
