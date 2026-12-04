// themeSwap's `mode` (js/ui/motion/surface/themeSwapPlay.js): a skin's flood plays the motion it lands on, not the one
// it leaves (user report: webcore → retrowave/vice played no neon; retrowave → webcore played neon).
import test from 'node:test';
import assert from 'node:assert/strict';
import { themeSwap } from '../../../js/ui/motion.js';
import { setMotionPrefs, motionMode } from '../../../js/ui/motion/motionPrefs.js';
import { withDoc, rootStub } from '../../helpers/motionRig.js';

// Whether the swap ran a view transition, and whether its Neon class went up for it.
const swapUnder = (now, landing) => {
  const was = motionMode();
  setMotionPrefs({ mode: now });
  const root = rootStub();
  const neon = new Set();
  root.classList.toggle = (c, on) => (on ? neon.add(c) : neon.delete(c));
  let transitions = 0, applied = 0;
  const doc = {
    documentElement: root, head: null, createElement: () => ({ style: {} }),
    startViewTransition: (cb) => { transitions++; cb(); return { ready: new Promise(() => {}), finished: new Promise(() => {}) }; },
  };
  const priorWin = globalThis.window;
  globalThis.window = { innerWidth: 300, innerHeight: 200 };
  try {
    withDoc(doc, () => themeSwap(() => { applied++; }, null, landing === undefined ? {} : { mode: landing }));
  } finally { globalThis.window = priorWin; setMotionPrefs({ mode: was }); }
  return { transitions, applied };
};

test('leaving a still skin for a neon one floods: the landing motion decides, not the one left', () => {
  assert.deepEqual(swapUnder('none', 'neon'), { transitions: 1, applied: 1 });
  assert.deepEqual(swapUnder('none', undefined), { transitions: 0, applied: 1 }, 'without a landing mode, None stands still');
});

test('leaving a neon skin for a still one plays nothing', () => {
  assert.deepEqual(swapUnder('neon', 'none'), { transitions: 0, applied: 1 });
});
