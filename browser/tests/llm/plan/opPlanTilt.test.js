// A plan tilt (js/llm/plan/opExecutors.js): its pivot is in the frame the model saw, so it maps
// through the plan's earlier crop and rotate (§1), and later points turn about it with the picture.
import { test } from 'node:test';
import assert from 'node:assert';
import { parseOpPlan, executeOpPlan } from '../../../js/llm/plan/opPlan.js';
import { plan, makeStub, drawnBy } from '../../helpers/opPlanRig.js';

const tiltStub = () => {
  const rig = makeStub();
  rig.stub.imageTurn = null;
  rig.stub.tilt = (degrees, at) => {
    rig.calls.push(['tilt', degrees, at]);
    rig.stub.imageTurn = { degrees: (rig.stub.imageTurn?.degrees ?? 0) + degrees, dx: 0, dy: 0 };
    return rig.stub;
  };
  return rig;
};
const tiltsOf = (calls) => calls.filter((c) => c[0] === 'tilt').map((c) => c.slice(1));
const near = (p, q) => Math.abs(p.x - q.x) < 1e-9 && Math.abs(p.y - q.y) < 1e-9;

test('crop then a pivoted tilt: the pivot shifts by the crop origin', async () => {
  const { stub, calls } = tiltStub();                    // 640x480
  await executeOpPlan(parseOpPlan(plan({
    actions: [{ op: 'crop', spec: { x1: '100px' } }, { op: 'tilt', degrees: 10, x: 150, y: 50 }],
  })), stub, {});
  assert.deepStrictEqual(tiltsOf(calls), [[10, { x: 50, y: 50 }]]);
});

test('rotate then a pivoted tilt: the pivot turns with the picture, unclamped', async () => {
  const { stub, calls } = tiltStub();                    // 640x480 → right → 480x640
  await executeOpPlan(parseOpPlan(plan({
    actions: [{ op: 'rotate', dir: 'right' }, { op: 'tilt', degrees: -5, x: -20, y: 30 }],
  })), stub, {});
  // One clockwise turn of a 640x480 view: (x, y) → (480 − y, x).
  assert.deepStrictEqual(tiltsOf(calls), [[-5, { x: 450, y: -20 }]]);
});

test('a tilt about the centre stays the centre, and a later layout turns about the mapped pivot', async () => {
  const { stub, calls } = tiltStub();
  await executeOpPlan(parseOpPlan(plan({
    actions: [
      { op: 'crop', spec: { x1: '100px' } },             // → 540x480, origin +100
      { op: 'tilt', degrees: 90, x: 200, y: 100 },       // pivot (100, 100) in the cropped frame
      { op: 'tilt', degrees: 0.5 },
      { op: 'layout', lines: [{ points: [{ x: 210, y: 100 }] }] },
    ],
  })), stub, {});
  assert.deepStrictEqual(tiltsOf(calls)[1], [0.5, { x: 270, y: 240 }]);
  // (210,100) −crop→ (110,100) −90° about (100,100)→ (100,110) −0.5° about the centre→
  const [pt] = drawnBy(calls)[0][0].points;
  const th = 0.5 * Math.PI / 180;
  const want = { x: 270 + Math.cos(th) * -170 - Math.sin(th) * -130, y: 240 + Math.sin(th) * -170 + Math.cos(th) * -130 };
  assert.ok(near(pt, want), `${JSON.stringify(pt)} vs ${JSON.stringify(want)}`);
});
