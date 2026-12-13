// The gather (js/ui/motion.js materialize = the removal reversed): the same flight path on an inverted sweep and the
// collapse's own timer (the veil that outranks it is a row in tests/ui/cssContracts/connect.test.js).
import { test } from 'node:test';
import assert from 'node:assert';
import {
  tileMotion, materialize, MATERIALIZE_CLASS, MATERIALIZE_VEIL_CLASS, LEAVE_MS, DISINTEGRATE_MS,
  TILE_JITTER_SHARE,
} from '../../../js/ui/motion.js';
import { FLIGHTS, moteFrame, alphaAt } from '../../../js/ui/dust/cloud.js';
import { rows } from '../../helpers/connectModalRig.js';

// ── The gather (materialize = the removal reversed) ─────────────────────────

test('tileMotion reverse: same flight path, inverted sweep', () => {
  const cols = 34;
  const rows = 16;
  const outTop = tileMotion(3, 0, cols, rows);
  const backTop = tileMotion(3, 0, cols, rows, true);
  // The path home is the scatter path played backwards — identical displacement.
  assert.strictEqual(outTop.dx, backTop.dx);
  assert.strictEqual(outTop.dy, backTop.dy);
  assert.strictEqual(outTop.rot, backTop.rot);
  assert.strictEqual(outTop.scale, backTop.scale);
  // Scatter: the top row leaves first. Gather: the first mote out is the LAST one home.
  const outBottom = tileMotion(3, rows - 1, cols, rows);
  const backBottom = tileMotion(3, rows - 1, cols, rows, true);
  assert.ok(outTop.delay < outBottom.delay, 'scatter sweeps top→bottom');
  assert.ok(backTop.delay > backBottom.delay, 'gather sweeps bottom→top');
  // The reversed sweep spans the same window: the gather's 0.4 share plus a mote's jitter,
  // itself a SHARE of the span (motion.js TILE_JITTER_SHARE), never a flat 60ms.
  assert.ok(backTop.delay <= DISINTEGRATE_MS * (0.4 + TILE_JITTER_SHARE));
});

test('materialize: expands on the collapse’s own timer; no veil without dust', async (t) => {
  // No DOM here, so the gather builds no tiles (disintegrate bails) — the row must
  // then expand un-veiled on LEAVE_MS, never hide behind a veil nothing will lift.
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const classes = new Set();
  const el = {
    classList: {
      add: (...c) => c.forEach((x) => classes.add(x)),
      remove: (...c) => c.forEach((x) => classes.delete(x)),
      contains: (c) => classes.has(c),
    },
  };
  let isDone = false;
  const p = materialize(el).then(() => { isDone = true; });
  assert.ok(classes.has(MATERIALIZE_CLASS), 'the box-expand class goes on immediately');
  assert.ok(!classes.has(MATERIALIZE_VEIL_CLASS), 'no dust → no veil (nothing would lift it)');
  t.mock.timers.tick(LEAVE_MS - 1);
  await Promise.resolve();
  assert.ok(classes.has(MATERIALIZE_CLASS) && !isDone, 'the expansion runs the collapse’s duration');
  t.mock.timers.tick(60_000);
  await p;
  assert.ok(!classes.has(MATERIALIZE_CLASS), 'cleaned up once the expansion is over');
});

test('materialize: a missing element resolves without touching anything', async () => {
  await materialize(null);   // must not throw — the add never depends on the animation
});

// The classes motion.js toggles exist with the reversed shapes (the expand mirrors rowLeave's collapse, the veil
// outranks the keyframes): rows in tests/ui/cssContracts/connect.test.js. The gather mirrors tileScatter.

test('the gather is the scatter reversed', () => {
  // The gather is the scatter reversed on the one canvas (js/ui/dust/cloud.js): a grain starts
  // where the scatter would have flung it and flies home to identity — tileGather, as numbers.
  assert.equal(FLIGHTS.gather.from, 'far', 'a gather grain starts where the scatter would have flung it');
  const grain = { x: 10, y: 20, dx: 30, dy: 40, mx: 18, my: 25, r: 3, s: 0.5, a: 1 };
  const flung = moteFrame(grain, 'gather', 0);
  assert.deepEqual([flung.x, flung.y], [40, 60], 'the far end of the throw');
  const home = moteFrame(grain, 'gather', 1);
  assert.deepEqual([home.x, home.y, home.r], [10, 20, 3], 'and flies home to identity');
  assert.equal(alphaAt(FLIGHTS.gather.alpha, 0), 0, 'invisible as it sets off');
  assert.equal(alphaAt(FLIGHTS.gather.alpha, 1), 1, 'full once home');
});
