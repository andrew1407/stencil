// The canvas tooltip's placement (js/ui/tip/placement.js): beside and below a cursor as it always stood, and centred
// above a fingertip for a touch, falling below it where the top runs out and held inside the view.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { placeTip, SCREEN_EDGE_PX, TIP_POINTER } from '../../../js/ui/tip/placement.js';

const VIEW = { width: 390, height: 844 };
const BOX = { width: 200, height: 120 };

test('a cursor: 15px right and down, flipped where the view runs out, never off its top-left', () => {
  assert.deepEqual(placeTip(BOX, 100, 300, VIEW), { left: 115, top: 315 });
  assert.deepEqual(placeTip(BOX, 300, 800, VIEW), { left: 85, top: 665 });
  assert.deepEqual(placeTip({ width: 400, height: 900 }, 100, 100, VIEW), { left: SCREEN_EDGE_PX, top: SCREEN_EDGE_PX });
});

test('a finger: centred over the touch, its bottom clear of the fingertip', () => {
  const { left, top } = placeTip(BOX, 195, 400, VIEW, TIP_POINTER.FINGER);
  assert.equal(left + BOX.width / 2, 195);
  assert.ok(top + BOX.height < 400 - 20, `the box ends above the finger (${top + BOX.height})`);
});

test('a finger near the top: the box goes below it, still clear of the fingertip', () => {
  const { top } = placeTip(BOX, 195, 60, VIEW, TIP_POINTER.FINGER);
  assert.ok(top > 60 + 20, `below the finger (${top})`);
});

test('a finger near a side: the box is held inside the view', () => {
  assert.equal(placeTip(BOX, 5, 400, VIEW, TIP_POINTER.FINGER).left, SCREEN_EDGE_PX);
  assert.equal(placeTip(BOX, 385, 400, VIEW, TIP_POINTER.FINGER).left, VIEW.width - BOX.width - SCREEN_EDGE_PX);
});

test('an unknown pointer is placed as a cursor', () => {
  assert.deepEqual(placeTip(BOX, 100, 300, VIEW, 'pen'), placeTip(BOX, 100, 300, VIEW));
});
