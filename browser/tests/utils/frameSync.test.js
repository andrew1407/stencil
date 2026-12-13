// The shared resize listener and the per-frame coalescer (js/utils/frameSync.js): one listener
// however many subscribe, one run per frame, a throwing subscriber strands nobody, and a burst
// of perFrame calls runs once with the newest arguments.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { onWindowResize, perFrame } from '../../js/utils/frameSync.js';

// A window that records its listeners and a rAF whose frames run only when flushed.
const install = (t) => {
  const listeners = [];
  const frames = [];
  globalThis.window = { addEventListener: (type, fn, opts) => listeners.push({ type, fn, opts }) };
  globalThis.requestAnimationFrame = (fn) => frames.push(fn);
  t.after(() => { delete globalThis.window; delete globalThis.requestAnimationFrame; });
  return { listeners, resize: () => listeners.forEach((l) => l.fn()), flush: () => frames.splice(0).forEach((fn) => fn()) };
};

test('every subscriber shares one passive listener and one run per frame, in subscription order', (t) => {
  const win = install(t);
  const ran = [];
  const offA = onWindowResize(() => ran.push('a'));
  const offB = onWindowResize(() => ran.push('b'));
  t.after(() => { offA(); offB(); });
  assert.equal(win.listeners.length, 1);
  assert.deepEqual([win.listeners[0].type, win.listeners[0].opts], ['resize', { passive: true }]);
  win.resize(); win.resize(); win.resize();
  assert.deepEqual(ran, [], 'nothing before the frame');
  win.flush();
  assert.deepEqual(ran, ['a', 'b'], 'three resizes, one run');
  win.resize();
  win.flush();
  assert.deepEqual(ran, ['a', 'b', 'a', 'b'], 'the next frame is free again');
});

test('a subscriber that throws strands nobody, and an unsubscribed one is not run', (t) => {
  const win = install(t);
  const ran = [];
  const offBad = onWindowResize(() => { throw new Error('measure failed'); });
  const offGone = onWindowResize(() => ran.push('gone'));
  const offLast = onWindowResize(() => ran.push('last'));
  t.after(() => { offBad(); offLast(); });
  offGone();
  win.resize();
  assert.doesNotThrow(win.flush);
  assert.deepEqual(ran, ['last']);
  win.resize();
  win.flush();
  assert.deepEqual(ran, ['last', 'last'], 'the throw did not leave the frame latched');
});

test('perFrame: a burst runs once on the frame with the newest arguments; without rAF it calls through', (t) => {
  const seen = [];
  const direct = perFrame((...a) => seen.push(a));
  direct(1); direct(2);
  assert.deepEqual(seen, [[1], [2]], 'no rAF (node): straight through');

  const win = install(t);
  const coalesced = perFrame((...a) => seen.push(a));
  seen.length = 0;
  coalesced('first', 1); coalesced('second', 2); coalesced('newest', 3);
  assert.deepEqual(seen, []);
  win.flush();
  assert.deepEqual(seen, [['newest', 3]]);
  coalesced('after');
  win.flush();
  assert.deepEqual(seen, [['newest', 3], ['after']], 'the frame after is its own burst');
});
