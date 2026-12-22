// The touch tooltip (js/core/touch/doubleTap.js, wired in input.js): a tap on a shape selects once the double-tap
// window has passed, a double tap shows the hover tooltip and selects nothing, drawing and empty-canvas taps click
// at once, and the next touch takes the tooltip down.
import { test, afterEach } from 'node:test';
import assert from 'node:assert/strict';
import { touchHandlers } from '../../../js/core/touch/input.js';
import { dropWaitingTap } from '../../../js/core/touch/doubleTap.js';
import { installGestureFlags } from '../../../js/core/pointer/gesture.js';
import constants from '../../../../common/config/constants.json' with { type: 'json' };

globalThis.document ??= { getElementById: () => null };
afterEach(dropWaitingTap);

class Host { gesture = 'none'; }
installGestureFlags(Host.prototype);

const WINDOW_MS = constants.POPOVER.doubleTapMs;
const touch = (x, y) => ({ clientX: x, clientY: y, identifier: 1 });
const ev = (touches, changed = touches) => ({ touches, changedTouches: changed, preventDefault() {} });

const rig = ({ point = null, drawing = false } = {}) => {
  const tips = [];
  const app = Object.assign(new Host(), {
    image: {}, scale: 1, isDrawing: drawing, drawMode: 'line', selectedLines: [], selectedLineIdx: -1,
    currentLine: { points: [] }, lines: [{ points: [{ x: 0, y: 0 }, { x: 50, y: 50 }] }],
    canvas: { width: 1000, height: 1000, style: {}, getBoundingClientRect: () => ({ left: 0, top: 0, width: 1000, height: 1000 }) },
    compareReadOnly: () => false,
    findNearestPointWithIdx: () => point,
    findNearestSegmentWithIdx: () => null,
    findLineAt: () => -1,
    deselectLine() {}, showSelectionPanel() {}, hideSelectionPanels() {}, saveHistory() {},
    color: '#f00', thickness: 2, pointSize: 4, style: 'solid', undonePoints: [],
    continueLineIdx: -1, continueInsertIdx: -1, renderer: { redraw() {} },
    coordTable: { update() {}, revealRow() {} },
    strokeFx: { release() {}, flyIn() {}, cancel() {} },
    tooltip: {
      applyTouch: (cx, cy, x, y) => tips.push({ cx, cy, x, y }),
      hide: () => tips.push('hide'),
    },
  });
  const ctrl = {
    app, touchSession: null, holdDrawing: false,
    armHold() {}, abandonHold() {}, moveTapGesture() {},
    endTapGesture: (st, tap) => tap(),
  };
  const h = touchHandlers(ctrl, { scrollLeft: 0, scrollTop: 0 });
  const tap = (x, y) => { h.onStart(ev([touch(x, y)])); h.onEnd(ev([], [touch(x, y)])); };
  const shown = () => tips.filter((t) => t !== 'hide');
  return { app, tips, shown, h, tap };
};

const ON_POINT = { point: { lineIdx: 0, ptIdx: 1 } };

test('a double tap on a point shows its tooltip at once and selects nothing', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const { app, shown, tap } = rig(ON_POINT);
  tap(50, 50);
  tap(51, 50);
  const [tip] = shown();
  assert.deepEqual([tip.cx, tip.cy, tip.x, tip.y], [51, 50, 51, 50]);
  t.mock.timers.tick(WINDOW_MS + 50);
  assert.equal(app.selectedLineIdx, -1, 'no bar opens under the gesture');
});

test('a single tap on a point selects once the double-tap window has passed, with no tooltip', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const { app, shown, tap } = rig(ON_POINT);
  tap(60, 60);
  assert.equal(app.selectedLineIdx, -1, 'held back for a second tap');
  t.mock.timers.tick(WINDOW_MS + 50);
  assert.equal(app.selectedLineIdx, 0);
  assert.equal(shown().length, 0);
});

test('two taps apart each select, and show nothing', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const { app, shown, tap } = rig(ON_POINT);
  tap(100, 100);
  tap(400, 100);
  assert.equal(app.selectedLineIdx, 0, 'the second tap runs the first one held back');
  t.mock.timers.tick(WINDOW_MS + 50);
  assert.equal(shown().length, 0);
});

test('drawing begun inside the window drops a held selection, never a point', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const { app, tap } = rig(ON_POINT);
  tap(150, 150);
  app.isDrawing = true;
  t.mock.timers.tick(WINDOW_MS + 50);
  assert.equal(app.selectedLineIdx, -1);
  assert.equal(app.currentLine.points.length, 0);
});

test('a double tap on empty canvas clicks at once, and shows nothing', () => {
  const { shown, tap } = rig();
  tap(300, 300);
  tap(301, 300);
  assert.equal(shown().length, 0);
});

test('a double tap while drawing breaks the chain at once and shows no tooltip', () => {
  const { app, shown, tap } = rig({ drawing: true });
  tap(100, 600);
  assert.equal(app.currentLine.points.length, 1, 'the first tap drops its point without waiting');
  tap(101, 600);
  assert.equal(shown().length, 0);
  assert.equal(app.isDrawing, true);
});

test('the next touch takes the tooltip down', () => {
  const { tips, h, tap } = rig(ON_POINT);
  tap(800, 800);
  tap(801, 800);
  h.onStart(ev([touch(10, 900)]));
  assert.equal(tips.at(-1), 'hide');
  h.onCancel();
});
