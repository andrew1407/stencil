// Neon's light canvas and flare sprites (js/ui/motion/genie/neonLight.js): a play's stop runs its `done` once however
// often it is called, and the sprite cache's cap bounds every sprite it holds, the per-colour-array ones included.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, installDom } from '../../../helpers/dom.js';
import { paintRecorder } from '../../../helpers/recordingCtx.js';

const frames = new Map();
let made = 0, cancelled = 0, nextId = 0;
installDom({ createElement: (tag) => { if (tag === 'canvas') made++; return createStubElement(tag, tag === 'canvas' ? { getContext: () => paintRecorder() } : {}); } }, {
  innerWidth: 1000, innerHeight: 800, devicePixelRatio: 1,
  performance: { now: () => 0 },
  requestAnimationFrame: (fn) => { frames.set(++nextId, fn); return nextId; },
  cancelAnimationFrame: (id) => { cancelled++; frames.delete(id); },
});
const { playLight, flare } = await import('../../../../js/ui/motion/genie/neonLight.js');

test('a light stopped twice, or stopped after it ended, runs `done` once and cancels no stale frame', () => {
  let done = 0;
  const stop = playLight({ left: 0, top: 0, w: 20, h: 20 }, 'x', 1, 100, () => {}, () => done++);
  stop(); stop();
  assert.equal(done, 1);
  assert.equal(cancelled, 1, 'the second stop touches nothing');
  const ended = playLight({ left: 0, top: 0, w: 20, h: 20 }, 'x', 1, 100, () => {}, () => done++);
  const [id, frame] = [...frames].at(-1);
  frames.delete(id);
  frame(500);   // past its end: it stops itself
  ended();
  assert.equal(done, 2, 'the caller\'s late stop does not run it again');
});

test('past the cap every sprite is dropped, so a colour seen before builds its sprite anew', () => {
  const ctx = paintRecorder();
  const first = [10, 20, 30];
  flare(ctx, 0, 0, first, 4, 1);
  const before = made;
  flare(ctx, 0, 0, first, 4, 1);
  assert.equal(made, before, 'found again without a new canvas');
  for (let i = 0; i < 40; i++) flare(ctx, 0, 0, [i, 1, 2], 4, 1);
  const after = made;
  flare(ctx, 0, 0, first, 4, 1);
  assert.equal(made, after + 1, 'the evicted colour is rebuilt, not served from a sprite the cap no longer counts');
});
