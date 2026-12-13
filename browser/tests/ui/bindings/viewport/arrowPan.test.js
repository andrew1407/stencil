// The arrow keys over the canvas (js/ui/bindings/viewport/arrowPan.js): with nothing selected a held arrow pans the
// viewport every frame (Shift faster, opposing arrows cancel) until let go or the window loses focus; with a line
// selected an arrow nudges it 1 px (Shift 10) and Alt+R+←/→ turns it 3°. A comparison view nudges nothing, a field
// keeps its arrows, and the other Alt/Ctrl/Meta chords pass by. A scroll of the viewport asks for a save.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../../helpers/dom.js';

const win = createStubElement('window');
const frames = [];
const doc = installDom({ autoCreateById: true }, { window: win, requestAnimationFrame: (fn) => frames.push(fn) });
const { wireArrowPan } = await import('../../../../js/ui/bindings/viewport/arrowPan.js');
const { wireScrollPersist } = await import('../../../../js/ui/bindings/viewport/scrollPersist.js');

const vp = doc.getElementById('canvas-viewport');
const app = {
  lines: [{ points: [{ x: 0, y: 0 }, { x: 100, y: 0 }] }], selectedLines: [], selectedLineIdx: -1, coordLineIdx: -1, focusedPtIdx: -1,
  isReadOnly: false, compareReadOnly: () => app.isReadOnly, renderer: { requestRedraw() {} }, coordTable: { update() {} },
  saveHistory() {}, saves: 0, storage: { saveSoon: () => { app.saves += 1; } },
};
wireArrowPan(app);
wireScrollPersist(app);

const key = (type, k, more = {}) => {
  const ev = { key: k, target: doc.body, prevented: false, preventDefault() { ev.prevented = true; }, ...more };
  doc.dispatch(type, ev);
  return ev;
};
const runFrames = (n) => { for (let i = 0; i < n && frames.length; i++) frames.shift()(); };
const at = () => [vp.scrollLeft, vp.scrollTop];
const reset = () => {
  for (const k of ['ArrowLeft', 'ArrowRight', 'ArrowUp', 'ArrowDown', 'Shift', 'r']) key('keyup', k);
  runFrames(5);
  Object.assign(vp, { scrollLeft: 0, scrollTop: 0 });
  Object.assign(app, { selectedLines: [], selectedLineIdx: -1, isReadOnly: false });
  app.lines[0].points = [{ x: 0, y: 0 }, { x: 100, y: 0 }];
};

test('a held arrow pans 7 px a frame, Shift 22, opposing arrows cancel, and letting go stops it', () => {
  reset();
  assert.equal(key('keydown', 'ArrowRight').prevented, true, 'the page does not scroll as well');
  runFrames(2);
  assert.deepEqual(at(), [14, 0]);
  key('keydown', 'ArrowDown');
  key('keydown', 'Shift');
  runFrames(1);
  assert.deepEqual(at(), [36, 22], 'two arrows go diagonally, Shift held runs faster');
  key('keydown', 'ArrowLeft');
  runFrames(1);
  assert.deepEqual(at(), [36, 44], 'left and right cancel');
  for (const k of ['ArrowRight', 'ArrowLeft', 'ArrowDown']) key('keyup', k);
  runFrames(3);
  assert.deepEqual([at(), frames.length], [[36, 44], 0], 'nothing held: the frames stop asking');
});

test('the window losing focus lets go of every held key', () => {
  reset();
  key('keydown', 'ArrowUp');
  runFrames(1);
  win.dispatch('blur', {});
  runFrames(3);
  assert.deepEqual([at(), frames.length], [[0, -7], 0]);
});

test('a field keeps its arrows, and Alt/Ctrl/Meta chords pass by', () => {
  reset();
  for (const more of [{ target: createStubElement('textarea') }, { altKey: true }, { ctrlKey: true }, { metaKey: true }]) {
    assert.equal(key('keydown', 'ArrowLeft', more).prevented, false, JSON.stringify(Object.keys(more)));
  }
  runFrames(3);
  assert.deepEqual(at(), [0, 0]);
});

test('with a line selected an arrow nudges it 1 px, Shift 10, and pans nothing', () => {
  reset();
  app.selectedLineIdx = 0;
  key('keydown', 'ArrowRight');
  key('keydown', 'ArrowDown', { shiftKey: true });
  runFrames(3);
  assert.deepEqual([app.lines[0].points, at()], [[{ x: 1, y: 10 }, { x: 101, y: 10 }], [0, 0]]);
});

test('Alt+R+→ turns the selected line 3° clockwise about its middle; R let go, Alt+→ is another chord\'s', () => {
  reset();
  app.selectedLineIdx = 0;
  key('keydown', 'r');
  assert.equal(key('keydown', 'ArrowRight', { altKey: true }).prevented, true);
  const [a, b] = app.lines[0].points;
  const turned = Math.atan2(b.y - a.y, b.x - a.x) * 180 / Math.PI;
  assert.ok(Math.abs(turned - 3) < 1e-9, `turned ${turned}°`);
  assert.ok(Math.abs((a.x + b.x) / 2 - 50) < 1e-9 && Math.abs((a.y + b.y) / 2) < 1e-9, 'about its middle');
  key('keyup', 'r');
  const before = JSON.stringify(app.lines[0].points);
  assert.equal(key('keydown', 'ArrowRight', { altKey: true }).prevented, false);
  assert.equal(JSON.stringify(app.lines[0].points), before);
});

test('a comparison view nudges and turns nothing: the arrows pan instead', () => {
  reset();
  Object.assign(app, { selectedLineIdx: 0, isReadOnly: true });
  key('keydown', 'r');
  key('keydown', 'ArrowRight', { altKey: true });
  key('keydown', 'ArrowRight');
  runFrames(1);
  assert.deepEqual([app.lines[0].points, at()], [[{ x: 0, y: 0 }, { x: 100, y: 0 }], [7, 0]]);
});

test('each scroll of the viewport asks the store for a save', () => {
  app.saves = 0;
  vp.dispatch('scroll', {});
  vp.dispatch('scroll', {});
  assert.equal(app.saves, 2);
});
