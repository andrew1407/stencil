// The control tooltip's MOTION (js/ui/tip/controlTooltip.js + components.css). Pinned: it fades and rises
// through a TRANSITION, not keyframes, because one shared element is re-pointed many times a second on
// a toolbar sweep and a transition re-aims from wherever it is; it cannot be STRANDED when the control
// under the pointer vanishes, since a detached element never fires pointerout; and pressing the
// shortcut the visible tooltip shows shakes that keycap instead of dismissing the tip.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { TIP_SHOW_DELAY_MS } from '../../../js/ui/motion.js';
import { COMPONENTS_CSS } from '../../helpers/css.js';
import { installTooltipPage } from '../../helpers/tooltipRig.js';
import { CANVAS_AREA, LEAVE_GRACE_MS } from '../../../js/ui/tip/controlTooltip.js';

const componentsCss = COMPONENTS_CSS;
const page = await installTooltipPage();

// ── 1. Appear / disappear ───────────────────────────────────────────────────

// The sand itself — rest and shown states, the transition, the mask grain, the origin — is CSS rows:
// tests/ui/cssContracts/tip.test.js. Two checks read across declarations and stay here.
const TIP_BLOCK = componentsCss.match(/#app-tooltip \{([\s\S]*?)\n\}/)[1];

// A transition is taken from the state it goes TO, so the base rule is the exit: readable fast, coming
// apart slowly — the reverse would make a toolbar sweep wait on the grain.
test('the tooltip is opaque sooner than it fades, so the grain is what you watch either way', () => {
  const shown = componentsCss.match(/#app-tooltip\.visible \{([\s\S]*?)\n\}/);
  assert.ok(shown, '`.visible` is the whole of the shown state, so removing it plays the exit');
  const ms = (css) => Number(css.match(/transition: opacity (\d+)ms/)[1]);
  assert.ok(ms(shown[1]) < ms(TIP_BLOCK),
    'opaque sooner than it fades, so the grain is what you watch either way');
});

test('no reflow: the sand is a mask, so the tooltip’s box never changes', () => {
  const block = TIP_BLOCK;
  // Only opacity / transform / mask move. Anything that resizes the box would break
  // place(), which measures offsetWidth to clamp the tip against the screen edge.
  for (const prop of ['width:', 'height:', 'padding:', 'margin:', 'font-size:']) {
    const after = block.slice(block.indexOf('--dissolve: 1;'));
    assert.ok(!after.includes(prop), `${prop} is not part of the effect`);
  }
});

test('positioning measures the LAYOUT box, so the entry scale cannot mis-clamp it', () => {
  // A client rect mid-transition reports the scaled box; clamping a tooltip near the
  // screen edge against a box 3% too small settles it a few pixels off the edge.
  page.reset();
  page.page.reduced = true;
  const el = page.control('Save (Ctrl+S)');
  page.over(el, { clientX: 950, clientY: 790 });
  page.run(TIP_SHOW_DELAY_MS);
  assert.ok(page.visible());
  assert.equal(page.tip.style.left, `${1000 - 120 - 10}px`, 'clamped by the 120px layout width, not the 116px painted one');
  assert.equal(page.tip.style.top, `${790 - 40 - 12}px`, 'and flipped above by the 40px layout height');
  page.move({ target: el, clientX: 2, clientY: 3 });
  assert.deepEqual([page.tip.style.left, page.tip.style.top], ['16px', '21px'], 'it follows the cursor');
  page.move({ target: el, clientX: -50, clientY: -50 });
  assert.deepEqual([page.tip.style.left, page.tip.style.top], ['10px', '10px'], 'and the window clamps still hold');
});

test('the show delay is unchanged — the transition is layered over it, not instead of it', () => {
  assert.equal(TIP_SHOW_DELAY_MS, 200, 'the shared wake-up delay keeps its value');
  page.reset();
  const el = page.control('Save (Ctrl+S)');
  page.over(el);
  assert.deepEqual(page.delays(), [TIP_SHOW_DELAY_MS], 'hovering arms the show on the shared delay');
  assert.equal(page.visible(), false, 'nothing shows before it');
  page.run(TIP_SHOW_DELAY_MS);
  assert.equal(page.visible(), true);
  // Every dismissal still goes through the one hide(), which clears that timer first.
  const dismissals = [['scroll', () => page.fire('scroll', {})], ['pointerdown', () => page.fire('pointerdown', {})],
    ['keydown', () => page.key({ key: 'x', code: 'KeyX' })], ['blur', () => page.blur()]];
  for (const [name, dismiss] of dismissals) {
    page.reset();
    page.over(page.control('Open (Ctrl+O)'));
    dismiss();
    assert.equal(page.run(TIP_SHOW_DELAY_MS), 0, `${name} drops the pending show`);
    assert.equal(page.visible(), false, `${name}: no tooltip wakes up afterwards`);
  }
});

// A flick off a control can cross half the window inside the leave grace: a tip still tracking the pointer then
// left (poured, shrank, dusted) from mid-canvas, far from the control it described (user report).
test('the tooltip stops following the pointer the moment it leaves the control', () => {
  page.reset();
  page.page.reduced = true;
  const el = page.control('Save (Ctrl+S)');
  page.over(el, { clientX: 110, clientY: 110 });
  page.run(TIP_SHOW_DELAY_MS);
  page.move({ target: el, clientX: 120, clientY: 112 });
  assert.deepEqual([page.tip.style.left, page.tip.style.top], ['134px', '130px'], 'on the control it follows');
  const gap = page.control('');   // the toolbar between two controls
  page.fire('pointerout', { target: el, relatedTarget: gap, clientX: 400, clientY: 500 });
  page.over(gap, { clientX: 400, clientY: 500 });
  page.move({ target: gap, clientX: 420, clientY: 520 });
  assert.ok(page.visible(), 'still up through the leave grace');
  assert.deepEqual([page.tip.style.left, page.tip.style.top], ['134px', '130px'], 'but it stays where the pointer left it');
});

// The grace exists for the gap between two controls; the canvas has none to hand over to (user request).
test('onto the canvas the tooltip goes at once, with no leave grace', () => {
  page.reset();
  const el = page.control('Save (Ctrl+S)');
  page.over(el);
  page.run(TIP_SHOW_DELAY_MS);
  const canvas = page.control('');
  canvas.closest = (sel) => (sel === CANVAS_AREA ? canvas : null);
  page.fire('pointerout', { target: el, relatedTarget: canvas, clientX: 400, clientY: 500 });
  assert.deepEqual([page.visible(), page.delays().includes(LEAVE_GRACE_MS)], [false, false]);
  page.over(page.control('Undo (Ctrl+Z)'));
  assert.ok(page.visible(), 'and back on the toolbar within the warm window the next tip shows at once');
});

// ── 2. Never stranded ───────────────────────────────────────────────────────

const shown = (text) => {
  page.reset();
  const el = page.control(text);
  page.over(el);
  page.run(TIP_SHOW_DELAY_MS);
  assert.ok(page.visible(), `${text} is up`);
  return el;
};

test('a tooltip whose control was removed from the document is dropped', () => {
  // Both pointer handlers check it: a fast sweep can produce moves with no `over`
  // in between, and a detached element never fires `pointerout` at all.
  shown('Save (Ctrl+S)').isConnected = false;
  page.move({ clientX: 111, clientY: 111 });
  assert.equal(page.visible(), false, 'guarded on pointermove');
  shown('Save (Ctrl+S)').isConnected = false;
  page.over(page.control(''));
  assert.equal(page.visible(), false, 'and on pointerover');
  for (const [ev, dismiss] of [['scroll', () => page.fire('scroll', {})], ['pointerdown', () => page.fire('pointerdown', {})]]) {
    shown('Save (Ctrl+S)');
    dismiss();
    assert.equal(page.visible(), false, `${ev} still dismisses`);
  }
  shown('Save (Ctrl+S)');
  page.blur();
  assert.equal(page.visible(), false, 'and so does the window losing focus');
});
