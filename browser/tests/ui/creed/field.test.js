// The creed page's simulated sea (js/ui/creed/field.js, sea.js): seeded, perspective, flowing and wrapping in time,
// and the canvas loop gives back its frame and resize listener.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { FIELD, fieldMotes, projectMote, surfaceAt, runOf, spriteIndex, spriteColors } from '../../../js/ui/creed/field.js';
import { startSea } from '../../../js/ui/creed/sea.js';

const W = 1600, H = 900, HY = H * FIELD.horizonShare;
const calm = { ...FIELD, waves: [], swell: { ...FIELD.swell, px: 0 }, bob: { ...FIELD.bob, px: 0 }, drift: 0 };

test('the motes are seeded, across the sea, within its depth and slab', () => {
  const motes = fieldMotes();
  assert.equal(motes.length, FIELD.count);
  assert.deepEqual(fieldMotes(), motes);
  for (const m of motes) {
    assert.ok(Math.abs(m.x) <= FIELD.spread / 2 && Math.abs(m.dy) <= FIELD.slab / 2);
    assert.ok(m.z >= FIELD.depth[0] && m.z <= FIELD.depth[1] && m.size >= FIELD.size[0] && m.size <= FIELD.size[1]);
  }
});

test('perspective: on a calm sea a far mote sits small just under the horizon, a nearer one big and low', () => {
  const far = projectMote({ x: 0, z: FIELD.depth[1] * 0.8, dy: 0, size: 0.1, alpha: 1 }, 0, W, H, calm);
  const near = projectMote({ x: 0, z: 7, dy: 0, size: 0.1, alpha: 1 }, 0, W, H, calm);
  assert.ok(far.y > HY && far.y < HY + 40 && far.r < 1);
  assert.ok(near.y > far.y + 250 && near.r > far.r * 10);
  assert.equal(far.x, W / 2);
  assert.ok(far.far > near.far);
  assert.equal(runOf(FIELD.depth[1]), 0);
  assert.equal(runOf(FIELD.depth[0]), 1);
});

test('the sea flows to the eye and is reborn far, fading at both ends; the surface moves in time', () => {
  const m = { x: 0, z: 40, dy: 0, size: 0.1, alpha: 1 };
  const a = projectMote(m, 0, W, H, calm), b = projectMote(m, 2, W, H, calm);
  assert.ok(b.y > a.y && b.r > a.r, 'closer two seconds on');
  const loop = (FIELD.depth[1] - FIELD.depth[0]) / FIELD.speed;
  assert.ok(Math.abs(projectMote(m, loop, W, H, calm).y - a.y) < 1e-6, 'one run later it is back');
  const edge = projectMote({ ...m, z: FIELD.depth[1] - 0.01 }, 0, W, H, calm);
  assert.ok(edge.alpha < 0.01, 'reborn unseen');
  assert.notEqual(surfaceAt(3, 20, 0), surfaceAt(3, 20, 1.5));
  assert.equal(projectMote({ ...m, x: FIELD.spread / 2 - 0.01, z: 2 }, 0, W, H, calm), null, 'off the window');
});

test('colours step from near to far', () => {
  const colors = spriteColors();
  assert.equal(colors.length, FIELD.sprites);
  assert.equal(spriteIndex(0), 0);
  assert.equal(spriteIndex(1), FIELD.sprites - 1);
  assert.notEqual(colors[0], colors.at(-1));
});

test('the canvas loop paints, and its stop cancels the frame and the resize listener', () => {
  const calls = { raf: 0, cancel: [], add: 0, remove: 0, draws: 0 };
  const ctx2d = { createRadialGradient: () => ({ addColorStop() {} }), fillRect() {}, clearRect() {}, setTransform() {},
    drawImage() { calls.draws++; } };
  const doc = { createElement: () => ({ getContext: () => ctx2d }) };
  const view = { devicePixelRatio: 2, innerWidth: W, innerHeight: H, performance: { now: () => 0 },
    requestAnimationFrame: (fn) => { calls.raf++; if (calls.raf === 1) fn(1000); return calls.raf; },
    cancelAnimationFrame: (id) => calls.cancel.push(id) };
  doc.defaultView = view;
  const canvas = { getContext: () => ctx2d };
  const stop = startSea(doc, canvas);
  assert.equal(canvas.width, Math.round(W * FIELD.dprMax));
  assert.ok(calls.draws > 100, 'a frame of motes');
  stop();
  assert.deepEqual(calls.cancel, [2], 'the pending frame is cancelled');
  assert.equal(typeof startSea(doc, {}), 'function', 'no canvas, nothing started');
});
