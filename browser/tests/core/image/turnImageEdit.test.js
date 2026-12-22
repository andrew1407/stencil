// The picture tilt (js/core/image/turn.js turnImageEdit): lines turn with it about the pivot, the
// angle stops where a line would leave the picture, a burst commits once, a preview never does.
import test from 'node:test';
import assert from 'node:assert/strict';
import constants from '../../../../common/config/constants.json' with { type: 'json' };
import { turnImageEdit } from '../../../js/core/image/turn.js';

const rig = (lines = []) => {
  const seen = { rebuilt: 0, after: 0, shown: 0 };
  const app = { originalImage: {}, cropRect: { x: 0, y: 0, width: 100, height: 50 }, lines, imageTurn: null,
    zoomPan: { viewAnchor: () => 'anchor' } };
  const model = { app, rebuildCroppedImage: () => { seen.rebuilt += 1; } };
  const hooks = { after: () => { seen.after += 1; }, show: () => { seen.shown += 1; } };
  return { app, model, hooks, seen };
};

test('a tilt about the centre keeps no shift and commits one step', () => {
  const { app, model, hooks, seen } = rig();
  assert.equal(turnImageEdit(model, 30, null, {}, hooks), 30);
  assert.deepEqual(app.imageTurn, { degrees: 30, dx: 0, dy: 0 });
  assert.deepEqual(seen, { rebuilt: 1, after: 1, shown: 0 });
});

test('the lines turn about the pivot, and the edge stops the angle', () => {
  const { app, model, hooks } = rig([{ points: [{ x: 50, y: 25 }, { x: 90, y: 25 }] }]);
  const applied = turnImageEdit(model, 90, { x: 50, y: 25 }, {}, hooks);
  assert.ok(applied > 0 && applied < 90, `stopped short at ${applied}`);
  const [a, b] = app.lines[0].points;
  assert.deepEqual(a, { x: 50, y: 25 }, 'the pivot stays put');
  assert.ok(Math.abs(b.y - 50) < 1e-6, 'the far point stops on the bottom edge');
  assert.ok(Math.abs(app.imageTurn.degrees - applied) < 1e-9);
});

test('a burst commits once after the run; a preview shows and never commits', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const { app, model, hooks, seen } = rig();
  for (let i = 0; i < 4; i++) turnImageEdit(model, 3, null, { burst: true }, hooks);
  assert.equal(seen.after, 0);
  t.mock.timers.tick(constants.DEBOUNCE.editCommitMs);
  assert.deepEqual([seen.after, seen.shown, app.imageTurn.degrees], [1, 4, 12]);
  turnImageEdit(model, 5, null, { preview: true }, hooks);
  t.mock.timers.tick(constants.DEBOUNCE.editCommitMs);
  assert.deepEqual([seen.after, app.imageTurn.degrees], [1, 17]);
});

test('a zero tilt changes nothing', () => {
  const { app, model, hooks, seen } = rig();
  assert.equal(turnImageEdit(model, 0, null, {}, hooks), 0);
  assert.deepEqual([app.imageTurn, seen.rebuilt, seen.after], [null, 0, 0]);
});

// Stands in for the browser's frame clock: callbacks run when the test says a frame passed.
const frameClock = (t) => {
  const queued = new Map();
  let next = 1;
  globalThis.requestAnimationFrame = (fn) => { queued.set(next, fn); return next++; };
  globalThis.cancelAnimationFrame = (id) => { queued.delete(id); };
  t.after(() => { delete globalThis.requestAnimationFrame; delete globalThis.cancelAnimationFrame; });
  return { frame() { const fns = [...queued.values()]; queued.clear(); for (const fn of fns) fn(); }, pending: () => queued.size };
};

test('a burst rebuilds the picture once a frame, for the newest turn, and lands it before the commit', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const clock = frameClock(t);
  const { app, model, hooks, seen } = rig();
  for (let i = 0; i < 4; i++) turnImageEdit(model, 3, null, { burst: true }, hooks);
  assert.deepEqual([seen.rebuilt, seen.shown, clock.pending()], [0, 0, 1]);
  clock.frame();
  assert.deepEqual([seen.rebuilt, seen.shown], [1, 1]);
  turnImageEdit(model, 3, null, { burst: true }, hooks);
  t.mock.timers.tick(constants.DEBOUNCE.editCommitMs);
  assert.deepEqual([seen.rebuilt, seen.shown, seen.after, clock.pending()], [2, 2, 1, 0], 'the commit drew it first');
  assert.equal(app.imageTurn.degrees, 15);
});

test('an edit that moves the turn before the frame leaves the pending burst picture undrawn', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const clock = frameClock(t);
  const { model, hooks, seen } = rig();
  turnImageEdit(model, 3, null, { burst: true }, hooks);
  turnImageEdit(model, 4, null, {}, hooks);
  assert.equal(seen.rebuilt, 1);
  clock.frame();
  assert.equal(seen.rebuilt, 1, 'the direct edit already rebuilt for the newer turn');
});
