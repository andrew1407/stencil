// js/ui/motion/flip.js endGlide: a glide whose frames never ran (the tab went behind as fullscreen ended) is cut
// short, the box back in flow with no pinned geometry or spacer left (user report: the frame sat far down the page).
import test from 'node:test';
import assert from 'node:assert/strict';

import { setMotionPrefs } from '../../../js/ui/motion/motionPrefs.js';

globalThis.requestAnimationFrame = () => 0;   // a hidden tab: no frame ever runs
globalThis.getComputedStyle = () => ({ position: 'static', margin: '0px' });
const spacers = [];
globalThis.document = { createElement: () => { const s = { style: {}, removed: false, remove() { s.removed = true; } }; spacers.push(s); return s; } };
const { glideFrom, endGlide } = await import('../../../js/ui/motion/flip.js');

const box = () => {
  const props = new Map();
  const classes = new Set();
  return {
    props,
    style: { setProperty: (p, v) => props.set(p, v), removeProperty: (p) => props.delete(p) },
    classList: { add: (c) => classes.add(c), remove: (c) => classes.delete(c), has: (c) => classes.has(c) },
    getBoundingClientRect: () => ({ left: 30, top: 400, width: 800, height: 500 }),
    before: () => {},
  };
};

test('a glide cut short leaves the box in flow, its spacer gone', (t) => {
  setMotionPrefs({ mode: 'slide' });
  t.after(() => { delete globalThis.document; delete globalThis.requestAnimationFrame; delete globalThis.getComputedStyle; });
  const el = box();
  glideFrom(el, { left: 0, top: 0, width: 1600, height: 1000 });
  assert.equal(el.props.get('position'), 'fixed', 'pinned at its start for the flight');
  endGlide(el);
  assert.equal(el.props.size, 0, 'no pinned geometry left');
  assert.ok(spacers.length === 1 && spacers[0].removed, 'the slot holder is gone');
  endGlide(el);
  endGlide(null);
});
