// The creed sea's loop (js/ui/creed/sea.js): every mote is repainted a frame, so the loop paints at most once a
// 60 Hz step however fast the display asks (a 30 Hz one while its paint is slow), and always asks for the next frame.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom } from '../../helpers/dom.js';

const { startSea } = await import('../../../js/ui/creed/sea.js');

test('a display faster than 60 Hz repaints the sea once a 16 ms step, not once a frame', (t) => {
  const frames = [];
  const doc = installDom({}, { matchMedia: () => ({ matches: false }) });
  t.after(() => doc.restore());
  let clears = 0;
  const ctx = new Proxy({
    clearRect() { clears++; },
    createRadialGradient: () => ({ addColorStop() {} }),
    getImageData: () => ({ data: [0, 0, 0, 255] }),
  }, { get: (o, k) => (k in o ? o[k] : () => {}), set: (o, k, v) => { o[k] = v; return true; } });
  const canvas = () => ({ getContext: () => ctx, style: {} });
  const view = { innerWidth: 320, innerHeight: 200, devicePixelRatio: 1, performance: { now: () => 0 },
    requestAnimationFrame: (fn) => frames.push(fn), cancelAnimationFrame: () => {} };
  const stop = startSea({ defaultView: view, createElement: canvas }, canvas());
  const step = (now) => frames.shift()(now);
  step(0);
  assert.equal(clears, 1, 'the first frame paints');
  for (const now of [8, 15]) step(now);
  assert.equal(clears, 1, 'a 120 Hz display\'s extra frames paint nothing');
  step(16.7);
  step(33.4);
  assert.equal(clears, 3, 'each 60 Hz frame paints');
  assert.equal(frames.length, 1, 'and every frame asks for exactly the next');
  stop();
});

test('a sea whose paint costs over 6 ms steps at 30 Hz, and back at 60 Hz once it is cheap again', (t) => {
  const frames = [];
  const doc = installDom({}, { matchMedia: () => ({ matches: false }) });
  t.after(() => doc.restore());
  let clears = 0, clock = 0, paintMs = 20;
  const ctx = new Proxy({
    clearRect() { clears++; clock += paintMs; },
    createRadialGradient: () => ({ addColorStop() {} }),
    getImageData: () => ({ data: [0, 0, 0, 255] }),
  }, { get: (o, k) => (k in o ? o[k] : () => {}), set: (o, k, v) => { o[k] = v; return true; } });
  const canvas = () => ({ getContext: () => ctx, style: {} });
  const view = { innerWidth: 320, innerHeight: 200, devicePixelRatio: 1, performance: { now: () => clock },
    requestAnimationFrame: (fn) => frames.push(fn), cancelAnimationFrame: () => {} };
  const stop = startSea({ defaultView: view, createElement: canvas }, canvas());
  let now = 0;
  const run = (ms) => { for (const end = now + ms; now < end; now += 16.7) frames.shift()(now); };
  run(400);
  const slow = clears;
  run(1000);
  assert.ok(Math.abs(clears - slow - 30) <= 2, `a slow paint steps at 30 Hz (${clears - slow} in a second)`);
  paintMs = 0;
  run(1000);
  const cheap = clears;
  run(1000);
  assert.ok(Math.abs(clears - cheap - 60) <= 2, `a cheap one is back at 60 Hz (${clears - cheap} in a second)`);
  stop();
});
