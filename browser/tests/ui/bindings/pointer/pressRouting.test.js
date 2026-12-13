// What a mouse press on the canvas starts (js/ui/bindings/pointer/controller.js): the compare divider first, then by
// buttons and keys — rect sweep, pull-out, whole-line drag, zoom rect, point / segment drag, pan — and a comparison
// view keeps only the pans. Then the moves the gesture owns: a pan scrolls by the pointer's travel (Shift 2.5×) and
// the divider follows the pointer.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, installDom } from '../../../helpers/dom.js';
import { activeGesture } from '../../../../js/core/pointer/gesture.js';

const win = createStubElement('window', { innerWidth: 800, innerHeight: 600 });
const doc = installDom({}, { window: win });
const viewport = doc.register('canvas-viewport', createStubElement('div'));
const { PointerController } = await import('../../../../js/ui/bindings/pointer/controller.js');

const LINE = { points: [{ x: 10, y: 10 }, { x: 90, y: 10 }] };
const app = {
  canvas: createStubElement('canvas', { width: 100, height: 100, getBoundingClientRect: () => ({ left: 0, top: 0, width: 100, height: 100 }) }),
  settings: { setCompareSplit: (f, o) => app.splits.push([f, o]) },
};
const fresh = (over = {}) => {
  for (const flag of ['isPanning', 'isDraggingPoint', 'isDraggingSegment', 'isDraggingLine', 'isZoomRectDragging',
    'isRectDrawDragging', 'isDraggingCompareSplit']) app[flag] = false;
  Object.assign(app, {
    image: {}, scale: 1, isDrawing: true, drawMode: 'line', compareMode: 'off', compareSplit: 0.5, compareHoldOriginal: false,
    lines: [structuredClone(LINE)], selectedLines: [], selectedLineIdx: -1, splits: [], pulled: [],
    readOnly: false, compareReadOnly: () => app.readOnly,
    near: { point: null, segment: null, line: -1, pull: false },
    findNearestPointWithIdx: () => app.near.point, findNearestSegmentWithIdx: () => app.near.segment,
    findLineAt: () => app.near.line, beginPullOutDrag: (x, y) => { app.pulled.push([x, y]); return app.near.pull; },
  }, over);
  app.canvas.style.cursor = '';
  return app;
};
fresh();
new PointerController(app).wirePanDrag();

const press = (keys = {}, at = { x: 30, y: 40 }) => {
  const ev = { button: 0, clientX: at.x, clientY: at.y, altKey: false, shiftKey: false, ctrlKey: false, metaKey: false,
    prevented: false, preventDefault() { ev.prevented = true; }, stopPropagation() {}, ...keys };
  app.canvas.dispatch('mousedown', ev);
  return ev;
};

test('each press starts the one gesture its buttons, keys and hit say', () => {
  const ON_LINE = { line: 0 }, ON_POINT = { point: { lineIdx: 0, ptIdx: 0 } }, ON_SEGMENT = { segment: { lineIdx: 0, ptIdx1: 0, ptIdx2: 1 } };
  const rows = [
    ['a plain press on the split divider', { compareMode: 'vertical' }, {}, {}, { x: 50, y: 40 }, 'compareSplit'],
    ['a plain press away from the divider', { compareMode: 'vertical' }, {}, {}, { x: 10, y: 40 }, 'none'],
    ['a plain press in rect mode', { drawMode: 'rect' }, {}, {}, undefined, 'rectDraw'],
    ['Alt+Ctrl on a line', {}, { pull: true }, { altKey: true, ctrlKey: true }, undefined, 'none'],
    ['Alt+Shift on a line', {}, ON_LINE, { altKey: true, shiftKey: true }, undefined, 'line'],
    ['Alt+Shift on nothing', {}, {}, { altKey: true, shiftKey: true }, undefined, 'pan'],
    ['Shift alone', {}, {}, { shiftKey: true }, undefined, 'zoomRect'],
    ['Alt on a point', {}, ON_POINT, { altKey: true }, undefined, 'point'],
    ['Alt on a segment', {}, ON_SEGMENT, { altKey: true }, undefined, 'segment'],
    ['Alt on nothing', {}, {}, { altKey: true }, undefined, 'pan'],
    ['the middle button', {}, ON_POINT, { button: 1 }, undefined, 'pan'],
    ['a plain left press', {}, ON_POINT, {}, undefined, 'none'],
    ['the right button', {}, {}, { button: 2 }, undefined, 'none'],
    ['Shift with no picture', { image: null }, {}, { shiftKey: true }, undefined, 'none'],
    ['a comparison view: Alt on a point', { readOnly: true }, ON_POINT, { altKey: true }, undefined, 'pan'],
    ['a comparison view: the middle button', { readOnly: true }, {}, { button: 1 }, undefined, 'pan'],
    ['a comparison view: Shift', { readOnly: true }, {}, { shiftKey: true }, undefined, 'none'],
    ['a comparison view in rect mode', { readOnly: true, drawMode: 'rect' }, {}, {}, undefined, 'none'],
  ];
  for (const [name, state, near, keys, at, want] of rows) {
    fresh(state);
    Object.assign(app.near, near);
    press(keys, at);
    assert.equal(activeGesture(app), want, name);
  }
});

test('Alt+Ctrl pulls a new point out where the press lands, and on no line falls back to the Alt gestures', () => {
  fresh();
  app.near.pull = true;
  assert.equal(press({ altKey: true, metaKey: true }).prevented, true);
  assert.deepEqual([app.pulled, app.canvas.style.cursor], [[[30, 40]], 'move']);
  fresh();
  press({ altKey: true, ctrlKey: true });
  assert.deepEqual([app.pulled.length, activeGesture(app)], [1, 'pan'], 'nothing to pull: Alt pans');
});

test('a whole-line drag on a line of a multi-selection carries every selected line', () => {
  fresh({ lines: [structuredClone(LINE), structuredClone(LINE), structuredClone(LINE)], selectedLines: [0, 2] });
  app.near.line = 2;
  press({ altKey: true, shiftKey: true });
  assert.deepEqual(app.draggingLine.multiOrig.map((m) => m.li), [0, 2]);
  fresh({ lines: [structuredClone(LINE), structuredClone(LINE)], selectedLines: [0, 1] });
  app.near.line = 0;
  press({ altKey: true, shiftKey: true });
  assert.equal(app.draggingLine.multiOrig.length, 2);
  fresh({ lines: [structuredClone(LINE), structuredClone(LINE), structuredClone(LINE)], selectedLines: [0, 2] });
  app.near.line = 1;
  press({ altKey: true, shiftKey: true });
  assert.equal(app.draggingLine.multiOrig, null, 'a line outside the selection drags alone');
});

test('a pan scrolls by the pointer\'s travel, Shift 2.5× faster, read per move', () => {
  fresh();
  Object.assign(viewport, { scrollLeft: 100, scrollTop: 100 });
  press({ button: 1 }, { x: 50, y: 50 });
  doc.dispatch('mousemove', { clientX: 40, clientY: 45, buttons: 4 });
  assert.deepEqual([viewport.scrollLeft, viewport.scrollTop], [110, 105]);
  doc.dispatch('mousemove', { clientX: 36, clientY: 45, buttons: 4, shiftKey: true });
  assert.deepEqual([viewport.scrollLeft, viewport.scrollTop], [120, 105]);
});

test('the split divider follows the pointer, as a share of the picture on its axis', () => {
  fresh({ compareMode: 'horizontal', compareSplit: 0.5 });
  press({}, { x: 10, y: 50 });
  doc.dispatch('mousemove', { clientX: 10, clientY: 25, buttons: 1 });
  assert.deepEqual(app.splits, [[0.25, { dragging: true }]]);
});
