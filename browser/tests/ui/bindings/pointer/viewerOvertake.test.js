// The host makes this guest a viewer mid-gesture (pair contract §6b): the drag, the stroke, the touch or
// the hold in flight is abandoned on the pairing change, so finishing it commits nothing — no undo step,
// no save — and the lines are the step on screen again. An editor guest's gesture carries on.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { EditingBase } from '../../../../js/core/app/editing.js';
import { HistoryStack, editorMemento } from '../../../../js/core/historyStack.js';
import { installGestureFlags } from '../../../../js/core/pointer/gesture.js';
import { releasePointer } from '../../../../js/core/pointer/release.js';
import { movePointTo } from '../../../../js/core/touch/dragGestures.js';
import { stopDrawingMode } from '../../../../js/core/draw/mode.js';
import { EVENTS } from '../../../../js/eventBus/appBus.js';
import { wireViewerOvertake } from '../../../../js/ui/bindings/pointer/viewerOvertake.js';

const HOST = 'https://abcd1234.pair.invalid';
class App extends EditingBase { gesture = 'none'; }
installGestureFlags(App.prototype);

const editor = () => {
  const rec = { save: 0, sync: 0, hold: 0 };
  const app = Object.assign(new App(), {
    rec, remoteLink: { address: HOST, remoteId: 'r1' }, gesture: 'none',
    pairing: { access: 'edit', viewing: (l) => app.pairing.access === 'view' && l?.address === HOST },
    lines: [{ color: '#111111', points: [{ x: 10, y: 20 }, { x: 30, y: 40 }] }],
    cropRect: { x: 0, y: 0, width: 100, height: 100 }, rotationQuarters: 0, mirrored: false,
    imageFilter: 'none', filterColor: '#7c3aed', isDrawing: false, currentLine: null, continueLineIdx: -1,
    history: new HistoryStack(), canvas: { style: {} },
    renderer: { redraw() {}, requestRedraw() {} }, coordTable: { refreshCoordRow() {}, update() {} },
    storage: { saveSoon() { rec.save++; } }, remoteSync: { scheduleRemoteSync() { rec.sync++; } },
    strokeFx: { cancel() {} }, imageModel: { restoreView: () => false }, zoomPan: { hideZoomRectOverlay() {} },
    input: { touchSession: null, abandonHold() { rec.hold++; } },
  });
  app.history.reset(editorMemento(app));
  const bus = new EventTarget();
  const off = wireViewerOvertake(app, bus);
  const demote = (access = 'view') => { app.pairing.access = access; bus.dispatchEvent(new Event(EVENTS.pairChanged)); };
  return { app, rec, demote, off };
};
const shown = (app) => JSON.stringify(app.lines);

test('demoted mid point drag: the release commits nothing and the point is back where the step has it', () => {
  const { app, rec, demote, off } = editor();
  const before = shown(app);
  app.isDraggingPoint = true;
  app.draggingPoint = { lineIdx: 0, ptIdx: 0 };
  movePointTo(app, app.draggingPoint, 99, 99);
  demote();
  releasePointer(app, { altKey: false });
  assert.equal(app.gesture, 'none');
  assert.equal(app.history.historyStep, 0, 'no undo step');
  assert.deepEqual([rec.save, rec.sync], [0, 0], 'nothing saved or sent');
  assert.equal(shown(app), before);
  assert.equal(rec.hold, 1, 'a hold armed under it is dropped too');
  off();
});

test('demoted mid stroke: drawing ends without the line, and stopping draws nothing', () => {
  const { app, rec, demote, off } = editor();
  const before = shown(app);
  Object.assign(app, { isDrawing: true, currentLine: { points: [{ x: 1, y: 1 }, { x: 2, y: 2 }] } });
  demote();
  stopDrawingMode(app);
  assert.equal(app.isDrawing, false);
  assert.equal(shown(app), before);
  assert.deepEqual([app.history.historyStep, rec.save], [0, 0]);
  off();
});

test('demoted mid touch drag: the touch session is dropped, so its touchend commits nothing', () => {
  const { app, demote, off } = editor();
  app.input.touchSession = { mode: 'point', dragged: true };
  app.isDraggingPoint = true;
  demote();
  assert.equal(app.input.touchSession, null);
  assert.equal(app.isDraggingPoint, false);
  app.input.touchSession = { mode: 'pinch' };
  demote();
  assert.deepEqual(app.input.touchSession, { mode: 'pinch' }, 'a pinch is the view, never an edit');
  off();
});

test('an editor guest\'s drag carries on through a pairing change, and its release commits', () => {
  const { app, rec, demote, off } = editor();
  app.isDraggingPoint = true;
  app.draggingPoint = { lineIdx: 0, ptIdx: 0 };
  movePointTo(app, app.draggingPoint, 99, 99);
  demote('edit');
  assert.equal(app.isDraggingPoint, true);
  releasePointer(app, { altKey: false });
  assert.equal(app.history.historyStep, 1);
  assert.equal(app.lines[0].points[0].x, 99);
  assert.equal(rec.save, 1);
  off();
});
