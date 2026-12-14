// A dashed or dotted line keeps visible gaps at every thickness (js/core/line/render.js dashFor):
// STROKE_DASH scales by max(1, thickness / unitThickness), the twin of core DashPattern::scaledFor.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { dashFor, drawLine } from '../../../js/core/line/render.js';
import { recordingCtx, argsOf } from '../../helpers/recordingCtx.js';
import constants from '../../../../common/config/constants.json' with { type: 'json' };

const { dashed, dotted, unitThickness } = constants.STROKE_DASH;

// The dash a line hands its canvas: drawLine's last non-empty setLineDash before the stroke.
const strokedDash = (style, thickness) => {
  const { ctx, calls } = recordingCtx({ width: 300, height: 40 });
  const fx = { pointsOf: (l) => l.points, scaleAt: () => 1, paintUnder() {}, paintOver() {} };
  const line = { points: [{ x: 10, y: 20 }, { x: 290, y: 20 }], color: '#000', thickness, style };
  drawLine({ ctx, app: { strokeFx: fx, showPoints: false } }, line);
  const dashes = argsOf(calls, 'setLineDash').map((a) => a[0]);
  return dashes.at(-2);
};

// The centreline px x is inked when a round-capped dash ([start, start + on], caps of
// thickness / 2 past each end) reaches its centre, as a canvas paints it.
const inkedAlong = (pattern, thickness, length) => {
  const [on, off] = pattern;
  const out = [];
  for (let x = 0; x < length; x++) {
    const c = x + 0.5;
    const start = Math.floor(c / (on + off)) * (on + off);
    const dist = Math.min(...[start - (on + off), start, start + on + off]
      .map((s) => (c < s ? s - c : c > s + on ? c - s - on : 0)));
    out.push(dist <= thickness / 2);
  }
  return out;
};

test('the table is px at unitThickness and below: thickness 2 hands the canvas the table itself', () => {
  assert.equal(unitThickness, 2);
  for (const t of [0.5, 1, 2]) {
    assert.deepEqual(strokedDash('dashed', t), dashed);
    assert.deepEqual(strokedDash('dotted', t), dotted);
  }
  assert.deepEqual(dashFor('solid', 12), []);
  assert.deepEqual(dashFor('dashed', Number.NaN), dashed);
});

test('a thicker line scales both lengths by thickness / unitThickness', () => {
  assert.deepEqual(strokedDash('dashed', 12), dashed.map((v) => v * 6));
  assert.deepEqual(strokedDash('dotted', 5), dotted.map((v) => v * 2.5));
});

test('at thickness 12 a dashed and a dotted line paint gaps; at 2 their ink is unchanged', () => {
  for (const style of ['dashed', 'dotted']) {
    const ink = inkedAlong(strokedDash(style, 12), 12, 280);
    assert.ok(ink.includes(false), `${style} at 12 px paints solid`);
    assert.ok(ink.includes(true));
    const thin = inkedAlong(strokedDash(style, 2), 2, 280);
    assert.deepEqual(thin, inkedAlong(constants.STROKE_DASH[style], 2, 280));
    assert.ok(thin.includes(false));
  }
});
