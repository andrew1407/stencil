// Neon's check and uncheck (js/ui/motion/control/checkNeon.js, ui/control/swap.js): a tick traces the box's rim and is
// shot in as a laser line; an untick burns out; at either end nothing of the light is left over the real box.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';

installMemoryStorage();
const { paintCheckNeon } = await import('../../../js/ui/motion/control/checkNeon.js');

const recorder = () => {
  const calls = [];
  const grad = { addColorStop: () => {} };
  return new Proxy({ calls }, {
    get: (t, k) => (k in t ? t[k] : /^create.*Gradient$/.test(k) ? () => grad : (...a) => { calls.push(k); }),
    set: (t, k, v) => { t[k] = v; return true; },
  });
};
const look = { radius: 10, colors: [[124, 58, 237], [60, 90, 240]] };
const BOX = { x: 12, y: 12, w: 16, h: 16 };
const strokes = (on, t) => { const ctx = recorder(); paintCheckNeon(ctx, BOX, on, t, look); return ctx.calls.filter((c) => c === 'stroke').length; };

test('a tick traces the rim first, then the tick joins it, and both burn out by the end', () => {
  assert.equal(strokes(true, 0.2), 8, 'the rim\'s two halves, four layers each');
  assert.equal(strokes(true, 0.6), 12, '…and the tick being shot in');
  assert.equal(strokes(true, 1), 0, 'nothing left over the real tick');
});

test('an untick burns the tick out while the rim retracts', () => {
  assert.equal(strokes(false, 0.05), 12, 'the whole lit box to start');
  assert.equal(strokes(false, 1), 0, 'gone by the end');
});
