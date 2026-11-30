// Neon's palette swap in the extension (src/lib/dust/neonSwap.js): the same length as the browser's, and nothing
// written before the shared painter (lib/motion/genie/neon.js) has loaded, so the swap falls back to its reveal.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { loadAccent } from '../../helpers/accentSandbox.js';

const SRC = readFileSync(new URL('../../../src/lib/dust/neonSwap.js', import.meta.url), 'utf8');

test('the swap is as long as the browser\'s, a Neon window\'s opening', async () => {
  const { NEON_SWAP_MS } = await import('../../../../browser/js/ui/motion/genie/neonSwap.js');
  assert.equal(Number(SRC.match(/const NEON_SWAP_MS = (\d+);/)[1]), NEON_SWAP_MS);
});

test('before the painter loads: no keyframes, no shape written, no light mounted', () => {
  const kit = loadAccent({ withViewTransitions: true, stored: { stencil_motion: 'neon' } }).kit;
  assert.equal(kit.neonKeyframes('k'), '');
  assert.equal(kit.mountNeonSwap([]), null);
  const root = { style: { setProperty: () => assert.fail('nothing written') }, classList: { toggle: () => {} } };
  assert.equal(kit.writeNeonShape(root, { x: 1, y: 1, w: 10, h: 10 }), false);
});

test('a box lights from the same edge as the browser\'s: the left, or the top when taller than wide', async () => {
  const { neonSwapSide } = await import('../../../../browser/js/ui/motion/genie/neonSwap.js');
  const kit = loadAccent().kit;
  for (const [w, h] of [[1100, 700], [520, 900], [600, 600], [300, 301]]) assert.equal(kit.neonSide(w, h), neonSwapSide(w, h), `${w}×${h}`);
});
