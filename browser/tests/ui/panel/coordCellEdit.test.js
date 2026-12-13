// A px cell's inline editor (js/ui/panel/coordTable.js #editCell): an arrow step previews on the canvas,
// Enter or blur commits it as one undo step, and Escape cancels — the stepped point goes back and no blur commits it.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement } from '../../helpers/dom.js';
import { rowsBody } from '../../helpers/coordTableRig.js';

let made = [];
globalThis.document = {
  createElement: (tag) => {
    const el = createStubElement(tag, { tabIndex: -1, querySelector: () => createStubElement('td'), focus() {}, select() {} });
    el.closest = () => el;
    made.push(el);
    return el;
  },
};
const { CoordTable } = await import('../../../js/ui/panel/coordTable.js');

const edit = (axis = 'x', over = {}) => {
  made = [];
  const body = rowsBody({ querySelector: () => null });
  const app = {
    history: [], redraws: 0,
    lines: [{ points: [{ x: 10, y: 10 }, { x: 20.4, y: 30 }] }], currentLine: null, selectedLineIdx: -1, coordLineIdx: 0,
    focusedPtIdx: -1, hoveredPtIdx: -1, unit: 'cm', pageSize: 'A4', canvas: { width: 100, height: 100 }, coordinatesBody: body,
    renderer: { redraw() { app.redraws += 1; } }, coordTable: { update() {} }, compareReadOnly: () => false,
    saveHistory() { app.history.push(app.lines[0].points.map((p) => ({ ...p }))); },
  };
  new CoordTable(app).update(app.lines[0].points, 0);
  Object.assign(app, over);
  const row = made.find((r) => String(r.dataset.ptIdx) === '1');
  const cell = createStubElement('td', { querySelector: () => null });
  cell.classList.add(`cell-px-${axis}`);
  body.listeners.dblclick[0]({ target: { closest: (sel) => (sel.includes('cell-px') ? cell : row) } });
  const inp = made.at(-1);
  const key = (k, extra = {}) => inp.dispatch('keydown', { key: k, preventDefault() {}, stopPropagation() {}, ...extra });
  return { app, cell, inp, key, point: app.lines[0].points[1] };
};

test('Escape cancels an arrow-stepped edit: the point is as stored, and the blur that follows commits nothing', () => {
  const { app, cell, inp, key, point } = edit('x');
  key('ArrowUp');
  key('ArrowUp', { shiftKey: true });
  assert.equal(point.x, 31, 'the steps preview on the model');
  key('Escape');
  assert.equal(point.x, 20.4, 'Escape puts the stored value back, fraction and all');
  assert.equal(String(cell.textContent), '20');
  inp.dispatch('blur');
  assert.equal(point.x, 20.4);
  assert.deepEqual(app.history, [], 'no undo step for a cancelled edit');
});

test('Escape with nothing stepped redraws nothing; Enter after a step commits one undo step', () => {
  const idle = edit('y');
  const before = idle.app.redraws;
  idle.key('Escape');
  assert.equal(idle.app.redraws, before);
  const { app, inp, key, point } = edit('y');
  inp.blur = () => inp.dispatch('blur');
  key('ArrowDown');
  key('Enter');
  assert.equal(point.y, 29);
  assert.equal(app.history.length, 1);
});

// [what is typed, the stored x after the blur, the undo steps it made]
const TYPED = [
  ['55', 55, 1],
  ['-5', -5, 1],
  ['99999999', 99999999, 1],
  ['12.9', 12, 1],
  ['20', 20.4, 0],
  ['', 20.4, 0],
  ['abc', 20.4, 0],
];
for (const [text, stored, steps] of TYPED) {
  test(`typing ${JSON.stringify(text)} then leaving the cell ${steps ? `stores ${stored} as one undo step` : 'changes nothing'}`, () => {
    const { app, inp, point } = edit('x');
    inp.value = text;
    inp.dispatch('blur');
    assert.equal(point.x, stored);
    assert.equal(app.history.length, steps);
  });
}

test('an edit opened and left untouched keeps the stored fraction and makes no undo step', () => {
  const { app, inp, key, point } = edit('x');
  inp.blur = () => inp.dispatch('blur');
  key('Enter');
  assert.equal(point.x, 20.4, 'the cell shows 20; the point is not rounded to it');
  assert.deepEqual(app.history, []);
});

test('a step previewed and then emptied, or stepped back, leaves the point as stored', () => {
  const emptied = edit('x');
  emptied.key('ArrowUp');
  assert.equal(emptied.point.x, 21);
  emptied.inp.value = '';
  emptied.inp.dispatch('blur');
  assert.equal(emptied.point.x, 20.4, 'no preview is left in the model without an undo step');
  assert.deepEqual(emptied.app.history, []);
  const back = edit('x');
  back.key('ArrowUp');
  back.key('ArrowDown');
  back.inp.dispatch('blur');
  assert.equal(back.point.x, 20.4);
  assert.deepEqual(back.app.history, []);
});

test('Shift steps by ten, an empty field steps nowhere, and a comparison view opens no editor', () => {
  const { inp, key, point } = edit('y');
  key('ArrowDown', { shiftKey: true });
  assert.equal(point.y, 20);
  inp.value = '';
  key('ArrowUp');
  assert.equal(point.y, 20, 'nothing to step from: the model is left alone');
  const live = edit('x');
  assert.equal(live.inp.className, 'coord-px-input');
  const locked = edit('x', { compareReadOnly: () => true });
  assert.notEqual(locked.inp.className, 'coord-px-input', 'the double click makes no field');
});
