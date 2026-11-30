// js/ui/skin/defaults.js: a reset returns to the look of the skin on — webcore still, no line drawing, Gray;
// aqua Sliding, Transition line drawing, Blue — else the app's own (Particles); the double-click table and the Visuals reset read it as they land.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom } from '../helpers/dom.js';

const doc = installDom();
await import('../../js/ui/webcore/toggle.js');
await import('../../js/ui/aqua/toggle.js');
const { defaultMotionMode, defaultDrawing, defaultAccent } = await import('../../js/ui/skin/defaults.js');
const { DEFAULTS } = await import('../../js/ui/control/reset/defaults.js');
const { DEFAULT_ACCENT } = await import('../../js/core/settings/accents.js');
const { DEFAULT_MOTION_MODE, DEFAULT_DRAWING_ANIMATIONS } = await import('../../js/ui/motion/motionPrefs.js');

const wear = (skin) => {
  if (skin) doc.documentElement.setAttribute('data-skin', skin);
  else doc.documentElement.removeAttribute('data-skin');
};
const control = { ownerDocument: doc };
const now = () => ({ mode: defaultMotionMode(), drawing: defaultDrawing(), accent: defaultAccent(),
  row: DEFAULTS['vs-motion-mode'](control), drawRow: DEFAULTS['vs-draw-anim'](control) });

test('no skin: the app\'s own defaults', () => {
  wear(null);
  assert.deepEqual(now(), { mode: DEFAULT_MOTION_MODE, drawing: DEFAULT_DRAWING_ANIMATIONS, accent: DEFAULT_ACCENT,
    row: DEFAULT_MOTION_MODE, drawRow: DEFAULT_DRAWING_ANIMATIONS });
});

test('webcore: still, no line drawing, Gray', () => {
  wear('webcore');
  assert.deepEqual(now(), { mode: 'none', drawing: 'none', accent: 'grey', row: 'none', drawRow: 'none' });
});

test('aqua: Sliding and Blue, the line drawing as Transition', () => {
  wear('aqua');
  assert.deepEqual(now(), { mode: 'slide', drawing: 'transition', accent: 'blue', row: 'slide', drawRow: 'transition' });
  wear(null);
  assert.equal(defaultAccent(), DEFAULT_ACCENT, 'the skin off: the app\'s own again');
});

test('no document (a worker, the CLI stub): the app\'s own', () => {
  assert.equal(defaultAccent(null), DEFAULT_ACCENT);
  assert.equal(defaultMotionMode(null), DEFAULT_MOTION_MODE);
});
