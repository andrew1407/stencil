// Neon's theme swap (js/ui/motion/genie/neonSwap.js, surface/themeSwapWindows.js): the page and each window light up as
// a Neon window opens — beams from the control that made the change, lit from the left edge rightwards — and their
// reveal runs on the light's own clock.
import { test } from 'node:test';
import assert from 'node:assert/strict';

const { paintNeonSwap, neonSwapKeyframes, neonSwapSide, NEON_SWAP_MS } = await import('../../../../js/ui/motion/genie/neonSwap.js');
const { neonLit } = await import('../../../../js/ui/motion/genie/neon.js');
const { GENIE_OPEN_MS } = await import('../../../../js/ui/motion/genie/flight.js');
const { nameSwapWindows } = await import('../../../../js/ui/motion/surface/themeSwapWindows.js');

const recorder = () => {
  const calls = [];
  const grad = { addColorStop: () => {} };
  return new Proxy({ calls }, {
    get: (t, k) => (k in t ? t[k] : /^create.*Gradient$/.test(k) ? () => grad : (...a) => { calls.push([k, ...a]); }),
    set: (t, k, v) => { t[k] = v; return true; },
  });
};
const look = { radius: 10, colors: [[124, 58, 237], [60, 90, 240]] };
const WIN = { left: 4, top: 4, width: 792, height: 592 };
const ICON = { left: 649, top: 39, width: 2, height: 2 };   // the control: the theme button, the logo

test('as long as a Neon window opening, lit from the left edge on the seam\'s own curve', () => {
  assert.equal(NEON_SWAP_MS, Math.round(GENIE_OPEN_MS * 1.3));
  const css = neonSwapKeyframes('k');
  assert.match(css, /^@keyframes k \{ 0% \{ clip-path: inset\(0 100% 0 0\); \}/, 'unlit at the start');
  assert.match(css, /100% \{ clip-path: inset\(0 0% 0 0\); \} \}$/, 'whole at the end');
  assert.match(css, new RegExp(`50% \\{ clip-path: inset\\(0 ${Math.round((1 - neonLit(0.5)) * 10000) / 100}% 0 0\\)`), 'the seam\'s place mid-way');
  assert.equal(neonSwapSide(1100, 700), 'left');
  assert.equal(neonSwapSide(400, 800), 'up', 'taller than wide: from the top');
  assert.match(neonSwapKeyframes('k', 'up'), /^@keyframes k \{ 0% \{ clip-path: inset\(0 0 100% 0\); \}/, 'lit downwards');
});

test('beams leave the control that made the change; unlit or whole, nothing is drawn', () => {
  const shooting = recorder();
  paintNeonSwap(shooting, [{ win: WIN, icon: ICON }], 0.8, look);
  assert.ok(shooting.calls.some(([k, x, y]) => k === 'moveTo' && x === 650 && y === 40), 'from the control');
  for (const p of [1, 0]) {
    const none = recorder();
    paintNeonSwap(none, [{ win: WIN, icon: ICON }], p, look);
    assert.equal(none.calls.filter(([k]) => k === 'stroke' || k === 'fill').length, 0, `p ${p}`);
  }
});

test('a window lights from its left edge on the same keyframes under Neon', () => {
  const el = { style: {}, contains: () => false, getBoundingClientRect: () => ({ left: 0, top: 0, right: 200, bottom: 100, width: 200, height: 100 }) };
  const doc = { querySelectorAll: () => [el], activeElement: null };
  const { css, release, boxes } = nameSwapWindows(null, 'neon', 672, 'ease', '.w', doc);
  assert.ok(css.includes(neonSwapKeyframes('swap-win-0-reveal')));
  assert.match(css, /::view-transition-new\(swap-win-0\) \{ animation: swap-win-0-reveal 672ms linear both;/);
  assert.equal(boxes.length, 1);
  release();
  assert.equal(el.style.viewTransitionName, '');
});
