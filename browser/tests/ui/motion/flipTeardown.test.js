// How a FLIP and a glide end (js/ui/motion/flip.js): a FLIP plays its inverse out over two frames and, past its
// length, takes off every style and the class it put on; a second FLIP of the same box clears the first's leftovers
// and its timer, so the first never cuts the second short. A box already where it was moves nothing and keeps nothing.
// A glide that runs its course gives the box back to the flow and lets go of the window's resize.
import test from 'node:test';
import assert from 'node:assert/strict';
import { setMotionPrefs, motionMs } from '../../../js/ui/motion/motionPrefs.js';
import { setClassList } from '../../helpers/dom.js';

const frames = [];
const listeners = new Set();
globalThis.requestAnimationFrame = (fn) => { frames.push(fn); return frames.length; };
globalThis.getComputedStyle = () => ({ position: 'fixed', margin: '0px' });
globalThis.window = { innerWidth: 1000, innerHeight: 800,
  addEventListener: (type, fn) => { if (type === 'resize') listeners.add(fn); },
  removeEventListener: (type, fn) => { if (type === 'resize') listeners.delete(fn); } };
const { flipFrom, glideFrom, FLIP_MS, FLIP_ACTIVE_CLASS } = await import('../../../js/ui/motion/flip.js');
setMotionPrefs({ mode: 'slide' });

const runFrames = () => { while (frames.length) frames.shift()(); };
const box = (rect = { left: 100, top: 100, width: 200, height: 100 }) => {
  const classes = new Set();
  const props = new Map();
  return {
    classes, props, rect,
    style: { transition: '', transform: '', transformOrigin: '', willChange: '',
      setProperty: (p, v) => props.set(p, v), removeProperty: (p) => props.delete(p) },
    classList: setClassList(classes),
    getBoundingClientRect() { return this.rect; },
    before() {},
  };
};
const leftovers = (el) => [el.style.transition, el.style.transform, el.style.transformOrigin, el.style.willChange, el.classes.has(FLIP_ACTIVE_CLASS)];
const CLEAN = ['', '', '', '', false];

test('a FLIP plays its inverse out over two frames, and past its length leaves nothing on the box', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const el = box();
  flipFrom(el, { left: 0, top: 0, width: 400, height: 200 });
  assert.equal(el.style.transform, 'translate(-100px, -100px) scale(2, 2)', 'it starts where it was');
  assert.ok(el.classes.has(FLIP_ACTIVE_CLASS));
  runFrames();
  assert.equal(el.style.transform, 'none', 'then flies home');
  t.mock.timers.tick(motionMs(FLIP_MS) + 89);
  assert.equal(el.style.transform, 'none', 'still flying a millisecond short');
  t.mock.timers.tick(1);
  assert.deepEqual(leftovers(el), CLEAN);
});

test('a second FLIP of the same box drops the first\'s timer: the first never ends the second early', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const el = box();
  flipFrom(el, { left: 0, top: 0, width: 400, height: 200 });
  runFrames();
  t.mock.timers.tick(motionMs(FLIP_MS));
  flipFrom(el, { left: 100, top: 0, width: 200, height: 100 });
  assert.equal(el.style.transform, 'translate(0px, -100px) scale(1, 1)', 'the second starts clean');
  runFrames();
  t.mock.timers.tick(200);   // past the first's end
  assert.equal(el.classes.has(FLIP_ACTIVE_CLASS), true, 'the second is still in flight');
  t.mock.timers.tick(motionMs(FLIP_MS));
  assert.deepEqual(leftovers(el), CLEAN);
});

test('a box already where it was moves nothing and keeps nothing; reduced motion touches nothing', () => {
  const el = box();
  flipFrom(el, { ...el.rect });
  assert.deepEqual([leftovers(el), frames.length], [CLEAN, 0]);
  setMotionPrefs({ mode: 'none' });
  try {
    flipFrom(el, { left: 0, top: 0, width: 400, height: 200 });
    assert.deepEqual([leftovers(el), frames.length], [CLEAN, 0]);
  } finally { setMotionPrefs({ mode: 'slide' }); }
});

test('a glide run to its end gives the box back to the flow and lets go of the window', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const el = box();
  glideFrom(el, { left: 0, top: 0, width: 400, height: 200 });
  assert.deepEqual([el.props.get('position'), listeners.size], ['fixed', 1], 'pinned, and following the window');
  runFrames();
  t.mock.timers.tick(motionMs(FLIP_MS) + 90);
  assert.deepEqual([el.props.size, el.classes.has(FLIP_ACTIVE_CLASS), listeners.size], [0, false, 0]);
});
