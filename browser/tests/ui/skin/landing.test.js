// What a skin's flood plays (js/ui/skin/adopt.js landingMode, session.js landing): going on, the skin's own motion;
// going off, the motion its give-back leaves, read before it runs.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { adoptLook } from '../../../js/ui/skin/adopt.js';
import { setMotionPrefs, motionMode } from '../../../js/ui/motion/motionPrefs.js';
import { createSkinSession } from '../../../js/ui/skin/session.js';

const app = { accent: 'pink', customAccent: null, accents: {} };

test('an off lands in the motion it gives back, known before the give-back runs', () => {
  setMotionPrefs({ mode: 'particles' });
  const giveBack = adoptLook(app, { motion: { mode: 'neon' }, accent: 'pink' });
  assert.equal(motionMode(), 'neon');
  assert.equal(giveBack.landingMode(), 'particles');
  giveBack();
  assert.equal(motionMode(), 'particles');
});

test('an off after the user picked their own motion lands in theirs', () => {
  setMotionPrefs({ mode: 'water' });
  const giveBack = adoptLook(app, { motion: { mode: 'none' }, accent: 'pink' });
  setMotionPrefs({ mode: 'fire' });
  assert.equal(giveBack.landingMode(), 'fire');
});

test('a skin going on lands in its own look\'s motion', () => {
  const skin = (mode) => createSkinSession({ name: 'x', look: { motion: { mode }, accent: 'pink' }, wear() {}, shed() {}, repaint() {} });
  assert.equal(skin('neon').landing(), 'neon');
  assert.equal(skin('none').landing(), 'none');
});
