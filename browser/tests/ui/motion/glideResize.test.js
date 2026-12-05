// js/ui/motion/flip.js glideFrom: the window growing mid-glide (the OS fullscreen taking back the browser's toolbar
// band) moves the landing with the window's edges, so no band of page opens under the frame; the listener goes with it.
import test, { after } from 'node:test';
import assert from 'node:assert/strict';

import { setMotionPrefs } from '../../../js/ui/motion/motionPrefs.js';

const frames = [];
globalThis.requestAnimationFrame = (fn) => { frames.push(fn); return frames.length; };
globalThis.getComputedStyle = () => ({ position: 'fixed', margin: '0px' });
const listeners = new Set();
globalThis.window = {
  innerWidth: 1440, innerHeight: 780,
  addEventListener: (type, fn) => { if (type === 'resize') listeners.add(fn); },
  removeEventListener: (type, fn) => { if (type === 'resize') listeners.delete(fn); },
};
const { glideFrom, endGlide } = await import('../../../js/ui/motion/flip.js');

after(() => { for (const k of ['window', 'requestAnimationFrame', 'getComputedStyle']) delete globalThis[k]; });

const runFrames = () => { while (frames.length) frames.shift()(); };
const resize = (w, h) => { Object.assign(window, { innerWidth: w, innerHeight: h }); for (const fn of [...listeners]) fn(); };

// A fixed frame landing beside a 340px chat: its box is the inline geometry once placed, else the window's.
const frame = () => {
  const props = new Map();
  const px = (k, d) => (props.has(k) ? parseFloat(props.get(k)) : d);
  return {
    props, offsetWidth: 0,
    style: { setProperty: (p, v) => props.set(p, v), removeProperty: (p) => props.delete(p) },
    classList: { add() {}, remove() {} },
    getBoundingClientRect: () => ({ left: px('left', 340), top: px('top', 0), width: px('width', window.innerWidth - 340), height: px('height', window.innerHeight) }),
    before() {},
  };
};

test('the window growing mid-glide carries the landing to its new foot, at once and at the end', () => {
  setMotionPrefs({ mode: 'slide' });
  const el = frame();
  glideFrom(el, { left: 370, top: 266, width: 1000, height: 450 });
  runFrames();
  assert.equal(el.props.get('height'), '780px', 'flying to the window as it stood');
  assert.equal(listeners.size, 1);
  resize(1440, 900);
  assert.equal(el.props.get('height'), '900px', 'the landing takes the 120px the window gained');
  assert.equal(el.props.get('width'), '1100px');
  endGlide(el);
  assert.equal(listeners.size, 0, 'the resize listener goes with the glide');
  assert.equal(el.props.size, 0);
});

test('a growth before the first frame moves the landing the flight then takes', () => {
  setMotionPrefs({ mode: 'slide' });
  Object.assign(window, { innerWidth: 1440, innerHeight: 780 });
  const el = frame();
  glideFrom(el, { left: 370, top: 266, width: 1000, height: 450 });
  resize(1440, 900);
  runFrames();
  assert.equal(el.props.get('height'), '900px');
  endGlide(el);
  assert.equal(listeners.size, 0);
});
