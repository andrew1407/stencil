import { test } from 'node:test';
import assert from 'node:assert/strict';
import { cropSizeLimits, sizeCropSide } from '../../../js/core/parse/cropSize.js';

const approx = (a, b, eps = 1e-9) => assert.ok(Math.abs(a - b) <= eps, `${a} ≈ ${b}`);
const ASPECT = 0.5;   // portrait, w/h

test('cropSizeLimits is the biggest box of the aspect inside the picture', () => {
  assert.deepEqual(cropSizeLimits(ASPECT, 1000, 1000), { width: 500, height: 1000 });
  assert.deepEqual(cropSizeLimits(2, 1000, 1000), { width: 1000, height: 500 });
});

test('a typed width drives the height by the aspect, about the same centre', () => {
  const cur = { x: 400, y: 400, width: 100, height: 200 };
  const r = sizeCropSide(cur, 'width', 200, ASPECT, 1000, 1000);
  assert.deepEqual(r, { x: 350, y: 300, width: 200, height: 400 });
});

test('a typed height drives the width', () => {
  const r = sizeCropSide({ x: 400, y: 400, width: 100, height: 200 }, 'height', 100, ASPECT, 1000, 1000);
  assert.deepEqual(r, { x: 425, y: 450, width: 50, height: 100 });
});

test('the side clamps to [1, the limit] and the box is moved back inside the picture', () => {
  const big = sizeCropSide({ x: 0, y: 0, width: 100, height: 200 }, 'width', 9999, ASPECT, 1000, 1000);
  assert.deepEqual(big, { x: 0, y: 0, width: 500, height: 1000 });
  const small = sizeCropSide({ x: 0, y: 0, width: 100, height: 200 }, 'height', 0, ASPECT, 1000, 1000);
  approx(small.height, 1);
  approx(small.width, 0.5);
  const edge = sizeCropSide({ x: 900, y: 800, width: 100, height: 200 }, 'width', 300, ASPECT, 1000, 1000);
  assert.deepEqual(edge, { x: 700, y: 400, width: 300, height: 600 });
});

test('a non-finite value or an empty picture leaves the box alone', () => {
  const cur = { x: 1, y: 2, width: 3, height: 6 };
  assert.deepEqual(sizeCropSide(cur, 'width', NaN, ASPECT, 1000, 1000), cur);
  assert.deepEqual(sizeCropSide(cur, 'width', 10, ASPECT, 0, 0), cur);
});
