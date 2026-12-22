// The turn about a pivot that stops at the image edge (core/line/transforms.js clampRotationAngle,
// core/draw/transformOps.js rotateSelectionAbout); core/tests/geometry/pointMath.test.cpp is its twin.
import test from 'node:test';
import assert from 'node:assert/strict';
import { flushCommits } from '../../../js/core/app/pendingCommit.js';
import { clampRotationAngleJS } from '../../../js/core/line/transforms.js';
import { rotateSelectionAbout } from '../../../js/core/draw/transformOps.js';

const near = (a, b, msg) => assert.ok(Math.abs(a - b) < 1e-6, `${msg}: ${a} vs ${b}`);

test('clampRotationAngle stops a sweep where a point would leave the image', () => {
  const pts = [{ x: 50, y: 50 }, { x: 90, y: 50 }];
  // (90,50) about (50,50) reaches y = 80 when sin(a) = 0.75.
  near(clampRotationAngleJS(pts, 50, 50, 1.5, 100, 80), Math.asin(0.75), 'clockwise stops at the bottom');
  near(clampRotationAngleJS(pts, 50, 50, -1.5, 100, 80), -1.5, 'counter-clockwise is free');
  near(clampRotationAngleJS(pts, 50, 50, 0.1, 100, 80), 0.1, 'a short turn is whole');
  near(clampRotationAngleJS([{ x: 150, y: 50 }], 50, 50, 1, 100, 80), 1, 'a point already outside is not held');
  near(clampRotationAngleJS(pts, 50, 50, 1.5, 0, 0), 1.5, 'no image, no bounds');
  near(clampRotationAngleJS(pts, 50, 50, 1e9, 100, 80), Math.asin(0.75), 'past a full turn: the first exit');
  near(clampRotationAngleJS([{ x: 50, y: 50 }], 50, 50, 1e9, 100, 80), 1e9, 'past a full turn: free when nothing leaves');
});

test('rotateSelectionAbout turns every selected line together about the pivot', (t) => {
  const app = {
    lines: [{ points: [{ x: 10, y: 10 }, { x: 20, y: 10 }] }, { points: [{ x: 30, y: 10 }] }],
    selectedLines: [0, 1], selectedLineIdx: 0, coordLineIdx: -1, focusedPtIdx: -1,
    canvas: { width: 100, height: 100 }, renderer: { requestRedraw() {} }, coordTable: { update() {} },
    saveHistory() {}, storage: { saveSoon() {} },
  };
  t.after(() => flushCommits(app));
  rotateSelectionAbout(app, 10, 10, Math.PI / 2);
  near(app.lines[0].points[1].x, 10, 'x'); near(app.lines[0].points[1].y, 20, 'y');
  near(app.lines[1].points[0].x, 10, 'x'); near(app.lines[1].points[0].y, 30, 'y');
  assert.deepEqual(app.lines[0].points[0], { x: 10, y: 10 }, 'the pivot point stays put');
});
