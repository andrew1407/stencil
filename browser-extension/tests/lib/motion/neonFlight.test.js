// Neon in the extension (src/lib/motion/genie/play.js): Sliding's flights painted by the browser's neon.js copy,
// a window's opening 1.3× slower, and every other mode left on the warp.
import { test } from 'node:test';
import assert from 'node:assert/strict';

let mode = 'slide';
globalThis.StencilMotion = { get: () => mode, reduced: () => false, particles: () => false, style: () => null };
const { neonPainter, modalOpenMs, GENIE_OPEN_MS } = await import('../../../src/lib/motion/genie/play.js');
const { motionMode, neonMotion } = await import('../../../src/lib/prefs/motionPrefs.js');
const { NEON_PAD_PX } = await import('../../../src/lib/motion/genie/neon.js');

test('Neon flies Sliding\'s geometry, painted as light', () => {
  mode = 'neon';
  assert.equal(motionMode(), 'slide', 'every Sliding gate opens');
  assert.equal(neonMotion(), true);
  assert.equal(neonPainter()?.pad, NEON_PAD_PX);
  assert.equal(modalOpenMs(), Math.round(GENIE_OPEN_MS * 1.3));
});

test('Sliding keeps its warp and its pace', () => {
  mode = 'slide';
  assert.equal(neonPainter(), null);
  assert.equal(modalOpenMs(), GENIE_OPEN_MS);
});
