// The drawing styles (js/core/line/strokeLooks.js, strokeFx.js): a vertex flies in the style in force when it
// started; Particles gathers motes and bursts them, Neon lays a glowing tube under a laser head; None flies nothing.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';

installMemoryStorage();
const { StrokeFx } = await import('../../../js/core/line/strokeFx.js');
const { STROKE_LOOKS } = await import('../../../js/core/line/strokeLooks.js');
const { setMotionPrefs, drawingStyle } = await import('../../../js/ui/motion/motionPrefs.js');

const recorder = () => {
  const calls = [];
  const grad = { addColorStop: () => {} };
  return new Proxy({ calls }, {
    get: (t, k) => (k in t ? t[k] : k === 'createRadialGradient' ? () => grad : (...a) => { calls.push(k); }),
    set: (t, k, v) => { t[k] = v; return true; },
  });
};
const count = (ctx, k) => ctx.calls.filter((c) => c === k).length;
const frame = (over) => ({ at: { x: 60, y: 20 }, pts: [{ x: 0, y: 0 }, { x: 60, y: 20 }], i: 1, fly: 0.5, ripple: 0,
  from: { x: 0, y: 0 }, to: { x: 60, y: 20 },
  color: '#ff00aa', r: 4, thickness: 2, seed: 7, ...over });

test('each style flies a record that keeps its look; None flies nothing', (t) => {
  t.after(() => setMotionPrefs({ drawing: 'particles' }));
  const line = { points: [{ x: 0, y: 0 }, { x: 60, y: 20 }] };
  for (const [style, look] of [['particles', STROKE_LOOKS.particles], ['neon', STROKE_LOOKS.neon], ['transition', null]]) {
    setMotionPrefs({ drawing: style });
    assert.equal(drawingStyle(), style);
    assert.equal(new StrokeFx({}, { schedule: () => 0 }).flyIn(line, 1)?.look, look, style);
  }
  setMotionPrefs({ drawing: 'none' });
  assert.equal(new StrokeFx({}, { schedule: () => 0 }).flyIn(line, 1), null);
});

test('Particles: the line draws from its start to the point under a tail of motes along all of it, that fades out', () => {
  const { point, hidesVertex } = STROKE_LOOKS.particles;
  const mid = point({ x: 0, y: 0 }, { x: 60, y: 20 }, 0.5);
  assert.ok(mid.x > 30 && mid.x < 60 && Math.abs(mid.y - mid.x / 3) < 1e-9, 'past half way at half time, on the line');
  assert.deepEqual(point({ x: 0, y: 0 }, { x: 60, y: 20 }, 1), { x: 60, y: 20 });
  assert.equal(hidesVertex, true);
  const flying = recorder();
  STROKE_LOOKS.particles.over(flying, frame({ at: { x: 45, y: 15 }, fly: 0.5 }));
  assert.equal(count(flying, 'arc'), 24 + 1, 'the tail (a mote per 3px, 24 at least), and the tip');
  const long = recorder();
  STROKE_LOOKS.particles.over(long, frame({ to: { x: 300, y: 0 }, at: { x: 150, y: 0 }, pts: [{ x: 0, y: 0 }, { x: 150, y: 0 }] }));
  assert.equal(count(long, 'arc'), 100 + 1, 'a longer line, a longer tail');
  const landed = recorder();
  STROKE_LOOKS.particles.over(landed, frame({ fly: 1, ripple: 0.5 }));
  assert.equal(count(landed, 'arc'), 24, 'the tail drifting off once landed');
});

test('Neon: a laser shot — straight, at one speed, quick — a tube under, a head with sparks over, a flash as it lands', () => {
  const { point, pace } = STROKE_LOOKS.neon;
  assert.deepEqual(point({ x: 0, y: 0 }, { x: 60, y: 20 }, 0.5), { x: 30, y: 10 }, 'on the straight line, half way at half time');
  assert.ok(pace < 0.5);
  const tube = recorder();
  STROKE_LOOKS.neon.under(tube, frame());
  assert.equal(count(tube, 'stroke'), 3, 'three glow layers');
  const head = recorder();
  STROKE_LOOKS.neon.over(head, frame());
  assert.ok(count(head, 'fill') >= 6, 'the head flare and its sparks');
  const flash = recorder();
  STROKE_LOOKS.neon.over(flash, frame({ fly: 1, ripple: 0.3 }));
  assert.equal(count(flash, 'stroke'), 4, 'four rays');
});
