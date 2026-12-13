// Dragging a connection row by mouse or by a long press (js/ui/connect/rowDrag.js): a drop on another row reorders
// around it, a drop clear of the window asks to disconnect, and anything else puts the list back as it was.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, installDom } from '../../helpers/dom.js';

const doc = installDom();
const { createConnectRowDrag } = await import('../../../js/ui/connect/rowDrag.js');

const URLS = ['http://a:1', 'http://b:1', 'http://c:1'];
const CARD = { left: 100, top: 100, right: 500, bottom: 400 };
const make = () => {
  const seen = { orders: [], renders: 0, asked: [] };
  const rows = URLS.map((url, i) => createStubElement('div', {
    url, dataset: { url }, getBoundingClientRect: () => ({ left: 120, top: 100 + i * 40, width: 300, height: 40 }),
    // The touch path flies a copy of the row under the finger.
    cloneNode: () => ghostOf(), setPointerCapture() {}, releasePointerCapture() {} }));
  rows.forEach((r) => { r.closest = (sel) => (sel === '.connect-row' ? r : null); });
  const cued = () => rows.filter((r) => r.classList.contains('connect-drop-before') || r.classList.contains('connect-drop-after'));
  const list = createStubElement('div', { querySelectorAll: cued });
  const overlay = createStubElement('div', { querySelector: () => ({ getBoundingClientRect: () => CARD }) });
  const drag = createConnectRowDrag({ list, overlay, mgr: () => ({ urls: URLS, reorder: (o) => seen.orders.push(o) }),
    render: () => { seen.renders += 1; }, confirmDisconnect: async (url) => { seen.asked.push(url); } });
  rows.forEach((r) => drag.attach(r, r.url));
  // Answers whether the row took the event (the stub hands each listener a copy, so the mark is kept here).
  const fire = (i, type, extra = {}) => {
    const took = { prevented: false };
    rows[i].dispatch(type, { target: { closest: () => null }, dataTransfer: { setData() {} }, preventDefault() { took.prevented = true; },
      stopPropagation() {}, clientX: 200, clientY: 200, ...extra });
    return took;
  };
  return { seen, rows, drag, fire, cued };
};
const ghostOf = () => {
  const el = createStubElement('div', { querySelectorAll: () => [], removeAttribute() {} });
  el.classList[Symbol.iterator] = function* () { yield* el.classes; };
  return el;
};
const yOf = (i, half) => 100 + i * 40 + (half === 'top' ? 5 : 35);

// [the row dragged, the row dropped on, the half of it, the order asked for]
const DROPS = [
  [0, 2, 'bottom', ['http://b:1', 'http://c:1', 'http://a:1']],
  [0, 2, 'top', ['http://b:1', 'http://a:1', 'http://c:1']],
  [2, 0, 'top', ['http://c:1', 'http://a:1', 'http://b:1']],
  [2, 0, 'bottom', ['http://a:1', 'http://c:1', 'http://b:1']],
  [1, 0, 'bottom', ['http://a:1', 'http://b:1', 'http://c:1']],
];
for (const [from, onto, half, order] of DROPS) {
  test(`row ${from} dropped on the ${half} half of row ${onto} asks for ${order.map((u) => u[7]).join('')}`, async () => {
    const { seen, rows, drag, fire, cued } = make();
    fire(from, 'dragstart');
    assert.ok(drag.isDragging() && rows[from].classList.contains('connect-dragging'));
    const over = fire(onto, 'dragover', { clientY: yOf(onto, half) });
    assert.ok(over.prevented, 'the row takes the drop');
    assert.deepEqual(cued(), [rows[onto]]);
    assert.ok(rows[onto].classList.contains(half === 'top' ? 'connect-drop-before' : 'connect-drop-after'));
    fire(onto, 'drop', { clientY: yOf(onto, half) });
    await rows[from].listeners.dragend[0]({ clientX: 900, clientY: 900 });
    assert.deepEqual(seen.orders, [order]);
    assert.deepEqual([seen.renders, seen.asked, cued(), drag.isDragging()], [1, [], [], false],
      'a reorder that ends outside the window is still a reorder, never a disconnect');
    assert.ok(!rows[from].classList.contains('connect-dragging'));
  });
}

test('a row let go clear of the window asks to disconnect it; let go inside, the list is only redrawn', async () => {
  const out = make();
  out.fire(1, 'dragstart');
  await out.rows[1].listeners.dragend[0]({ clientX: 50, clientY: 200 });
  assert.deepEqual([out.seen.asked, out.seen.renders, out.seen.orders], [['http://b:1'], 0, []]);
  const inside = make();
  inside.fire(1, 'dragstart');
  await inside.rows[1].listeners.dragend[0]({ clientX: 200, clientY: 200 });
  assert.deepEqual([inside.seen.asked, inside.seen.renders], [[], 1]);
});

test('a drag that starts on a field or a button never begins, and a row is no target for itself or for a foreign drag', () => {
  const { seen, drag, fire, cued } = make();
  const refused = fire(0, 'dragstart', { target: { closest: (sel) => (sel === 'input,button' ? {} : null) } });
  assert.ok(refused.prevented && !drag.isDragging());
  assert.ok(!fire(1, 'dragover').prevented, 'nothing of ours is in the air: a file dragged over is not taken');
  fire(1, 'drop');
  fire(0, 'dragstart');
  assert.ok(!fire(0, 'dragover').prevented, 'its own row');
  fire(0, 'drop');
  assert.deepEqual([seen.orders, cued()], [[], []]);
});

test('the cue follows the pointer from row to row and goes when it leaves', () => {
  const { rows, fire, cued } = make();
  fire(0, 'dragstart');
  fire(1, 'dragover', { clientY: yOf(1, 'top') });
  fire(2, 'dragover', { clientY: yOf(2, 'bottom') });
  assert.deepEqual(cued(), [rows[2]], 'one cue at a time');
  fire(2, 'dragleave');
  assert.deepEqual(cued(), []);
});

// The touch path (js/ui/canvas/touchDrag.js): a finger held still for the long press picks the row up, and from then
// on it drags as the mouse does; a finger that travels first is a scroll, and the row never moves.
const touch = (rows, i, type, x, y) => rows[i].dispatch(type, { pointerType: 'touch', pointerId: 7, clientX: x, clientY: y,
  cancelable: true, target: { closest: () => null }, preventDefault() {} });

test('a long press picks a row up by touch; dropped on the top half of another row, it goes before it', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const { seen, rows, drag, cued } = make();
  doc.elementFromPoint = () => rows[0];
  touch(rows, 2, 'pointerdown', 200, yOf(2, 'top'));
  t.mock.timers.tick(279);
  assert.equal(drag.isDragging(), false, 'not yet: a tap or a scroll may still be meant');
  t.mock.timers.tick(1);
  assert.ok(drag.isDragging() && rows[2].classList.contains('connect-dragging'), 'held: the row is picked up');
  touch(rows, 2, 'pointermove', 200, yOf(0, 'top'));
  assert.deepEqual(cued(), [rows[0]]);
  assert.ok(rows[0].classList.contains('connect-drop-before'));
  touch(rows, 2, 'pointerup', 200, yOf(0, 'top'));
  assert.deepEqual([seen.orders, seen.renders, seen.asked, drag.isDragging(), cued()],
    [[['http://c:1', 'http://a:1', 'http://b:1']], 1, [], false, []]);
});

test('a finger that travels before the long press is a scroll: the row is never picked up', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const { seen, rows, drag } = make();
  touch(rows, 1, 'pointerdown', 200, 150);
  touch(rows, 1, 'pointermove', 200, 170);
  t.mock.timers.tick(1000);
  touch(rows, 1, 'pointerup', 200, 170);
  assert.deepEqual([drag.isDragging(), seen.orders, seen.renders, seen.asked], [false, [], 0, []]);
});

test('a row held and let go clear of the window asks to disconnect; a cancelled hold puts the list back', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const { seen, rows, drag } = make();
  doc.elementFromPoint = () => null;
  touch(rows, 1, 'pointerdown', 200, 150);
  t.mock.timers.tick(280);
  touch(rows, 1, 'pointerup', 900, 900);
  await Promise.resolve();
  assert.deepEqual([seen.asked, seen.orders], [['http://b:1'], []]);
  touch(rows, 0, 'pointerdown', 200, 110);
  t.mock.timers.tick(280);
  touch(rows, 0, 'pointercancel', 200, 110);
  assert.deepEqual([seen.renders, drag.isDragging(), rows[0].classList.contains('connect-dragging')], [1, false, false]);
});

test('a mouse press never starts the touch path: the mouse drags through the page\'s own drag and drop', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const { rows, drag } = make();
  rows[0].dispatch('pointerdown', { pointerType: 'mouse', pointerId: 1, clientX: 200, clientY: 110, target: { closest: () => null } });
  t.mock.timers.tick(1000);
  assert.equal(drag.isDragging(), false);
});
