// Neon's show and hide (js/ui/motion/control/revealNeon.js, revealControls.js, the project name's buttons): a show
// traces the rim in two arms with hot tips and lands in a flash; a hide flickers and retracts; nothing is left at
// either end; and under Neon a group's reveal plays it where Sliding would slide the group. A check (checkNeon.js,
// ui/control/swap.js) traces the box's rim and shoots its tick in as a laser line; an untick burns out.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';
import { paintRecorder } from '../../helpers/recordingCtx.js';
import { installDom, createStubElement } from '../../helpers/dom.js';

installMemoryStorage();
const { paintRevealNeon, neonReveal } = await import('../../../js/ui/motion/control/revealNeon.js');
const { paintCheckNeon } = await import('../../../js/ui/motion/control/checkNeon.js');

const recorder = () => paintRecorder();
const look = { radius: 10, colors: [[124, 58, 237], [60, 90, 240]] };
const BOX = { x: 14, y: 14, w: 120, h: 28 };
const frame = (on, t) => { const ctx = recorder(); paintRevealNeon(ctx, BOX, on, t, look, 6); return ctx.calls; };
const count = (calls, k) => calls.filter((c) => c === k).length;

test('a show traces both arms of the rim with hot tips, then flashes, and leaves nothing at the end', () => {
  const early = frame(true, 0.2);
  assert.equal(count(early, 'stroke'), 8, 'two arms, four layers each');
  assert.equal(count(early, 'arc'), 2, 'a hot tip on each arm');
  assert.ok(count(frame(true, 0.7), 'arc') >= 1, 'the landing flash');
  assert.equal(count(frame(true, 1), 'stroke'), 0);
});

test('a hide starts from the whole lit rim and is gone by the end', () => {
  assert.equal(count(frame(false, 0.05), 'stroke'), 8);
  assert.equal(count(frame(false, 1), 'stroke'), 0);
});

test('nothing plays without a page to paint on', () => {
  assert.equal(neonReveal(null, true), false);
  assert.equal(neonReveal({ getBoundingClientRect: () => ({ left: 0, top: 0, width: 40, height: 20 }) }, true), false);
});

// A page the light can be painted on: each light is a canvas of the reveal-neon class in the body.
const lightPage = () => {
  const doc = installDom({}, { requestAnimationFrame: () => 1, cancelAnimationFrame() {},
    getComputedStyle: () => ({ getPropertyValue: () => '', borderRadius: '6px', display: 'inline-flex', width: '80px', height: '24px' }) });
  doc.createElement = (tag) => createStubElement(tag, tag === 'canvas' ? { getContext: () => paintRecorder() } : {});
  doc.querySelectorAll = () => [];
  const lights = () => doc.body.children.filter((c) => c.className === 'reveal-neon').length;
  const control = (display = 'inline-flex') => {
    const el = createStubElement('span', { getBoundingClientRect: () => ({ left: 10, top: 10, width: 80, height: 24, right: 90, bottom: 34 }),
      animate: () => ({ cancel() {}, finished: Promise.resolve(), addEventListener() {} }), isConnected: true, querySelectorAll: () => [] });
    el.style.display = display;
    return el;
  };
  return { doc, lights, control };
};

test('under Neon a control shown or hidden in place is traced in light, before Sliding\'s or Transition\'s own flow', async () => {
  const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
  const { revealInPlace } = await import('../../../js/ui/motion/control/modeGhost.js');
  const page = lightPage();
  try {
    setMotionPrefs({ mode: 'neon' });
    assert.equal(revealInPlace(page.control(), true), true);
    assert.equal(revealInPlace(page.control(), false, { brisk: true }), true);
    assert.equal(page.lights(), 2, 'one light each way');
    for (const mode of ['slide', 'transition']) {
      setMotionPrefs({ mode });
      revealInPlace(page.control(), true);
      assert.equal(page.lights(), 2, `${mode} plays its own flow, no light`);
    }
  } finally { setMotionPrefs({ mode: 'none' }); page.doc.restore(); }
});

test('under Neon a group\'s reveal is traced in light where Sliding would slide it', async () => {
  const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
  const { revealControls } = await import('../../../js/ui/motion/control/revealControls.js');
  const page = lightPage();
  try {
    setMotionPrefs({ mode: 'neon' });
    revealControls(page.control('none'), true, 'inline-flex', { dust: false });
    assert.equal(page.lights(), 1);
  } finally { setMotionPrefs({ mode: 'none' }); page.doc.restore(); }
});

// Call-site arguments with no behaviour of their own to observe in this rig: the formula inputs led out of their pill
// (the `from` a group's light starts at) and the name buttons' brisk dust.
test('the formula inputs are led out of the f(x,y) pill, and the name buttons\' hover reveals in place, briskly', () => {
  const mirrors = readFileSync(new URL('../../../js/ui/settings/settingMirrors.js', import.meta.url), 'utf8');
  assert.match(mirrors, /revealControls\(el\('formula-inputs'\), checked, 'inline-flex', \{ from: /, 'the formula inputs are led out of the f(x,y) pill');
  const name = readFileSync(new URL('../../../js/ui/bindings/controls/projectNameField.js', import.meta.url), 'utf8');
  assert.match(name, /revealInPlace\(b, true, \{ brisk: true \}\)/);
  assert.match(name, /revealInPlace\(b, false, \{ brisk: true \}\)/);
});
// A checkbox's light, on a 16px box.
const CHECK_BOX = { x: 12, y: 12, w: 16, h: 16 };
const strokes = (on, t) => { const ctx = recorder(); paintCheckNeon(ctx, CHECK_BOX, on, t, look); return ctx.calls.filter((c) => c === 'stroke').length; };

test('a tick traces the rim first, then the tick joins it, and both burn out by the end', () => {
  assert.equal(strokes(true, 0.2), 8, 'the rim\'s two halves, four layers each');
  assert.equal(strokes(true, 0.6), 12, '…and the tick being shot in');
  assert.equal(strokes(true, 1), 0, 'nothing left over the real tick');
});

test('an untick burns the tick out while the rim retracts', () => {
  assert.equal(strokes(false, 0.05), 12, 'the whole lit box to start');
  assert.equal(strokes(false, 1), 0, 'gone by the end');
});

test('under Neon a ticked box stays empty until its light lands, and an unticked one is never held', async () => {
  const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
  const { checkNeon, CHECK_LIT_CLASS } = await import('../../../js/ui/motion/control/checkNeon.js');
  const page = lightPage();
  let frame = null;
  globalThis.requestAnimationFrame = (f) => { frame = f; return 1; };
  const held = (el) => el.classList.contains(CHECK_LIT_CLASS);
  try {
    setMotionPrefs({ mode: 'neon' });
    const box = page.control();
    assert.equal(checkNeon(box, true), true);
    assert.equal(held(box), true, 'held from the first frame');
    frame(performance.now() + 1e5);
    assert.equal(held(box), false, 'given back as the light lands');
    checkNeon(box, true);
    checkNeon(box, false);
    assert.equal(held(box), false, 'an untick takes the hold off a tick still on its way');
    checkNeon(box, true);
    assert.equal(held(box), true, 'a burst ends on the last tick');
  } finally { setMotionPrefs({ mode: 'none' }); page.doc.restore(); }
});
