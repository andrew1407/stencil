// Sliding's toast (js/ui/shell/notifications.js): poured out of the free area's left edge by the genie, it lands
// held, as every poured box does (motion/genie/window.js) — its CSS entrance would replay were the hold dropped —
// while a show's notice, which has no entrance, gives the hold back so its shine runs; a leaving toast is never held.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDustPage, rect } from '../../helpers/dustRig.js';
import { createStubElement } from '../../helpers/dom.js';
import { recordingCtx } from '../../helpers/recordingCtx.js';

const { StencilNotifications } = await import('../../../js/ui/shell/notifications.js');
const { GENIE_HOLD_CLASS, GENIE_DRIVEN_CLASS } = await import('../../../js/ui/motion/genie/window.js');
const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');

// A page the genie can photograph on: a clone, a serializer, a decoded image and canvases that take any call.
const pourPage = (t) => {
  const frames = [];
  const page = installDustPage(t, {
    requestAnimationFrame: (fn) => frames.push(fn),
    Image: class { decode() { return Promise.resolve(); } },
    XMLSerializer: class { serializeToString() { return '<div/>'; } },
    getComputedStyle: () => ({ length: 0, getPropertyValue: () => '' }),
    innerWidth: 1280, innerHeight: 800,
  });
  const part = () => ({ innerHTML: '', textContent: '' });
  const el = (tag) => {
    const parts = {};
    return createStubElement(tag, {
      getBoundingClientRect: () => rect(20, 600, 300, 44), offsetWidth: 300, offsetHeight: 44, isConnected: true,
      querySelector: (sel) => (parts[sel] ||= part()), querySelectorAll: () => [],
      cloneNode: () => el(tag), getContext: () => recordingCtx().ctx,
    });
  };
  Object.assign(page.doc, { createElement: el, createElementNS: (_ns, tag) => el(tag), styleSheets: [] });
  const stack = new StencilNotifications();
  stack.children = [];
  stack.appendChild = (child) => { child.parentNode = stack; stack.children.push(child); };
  // The picture is taken over a few awaits; then one round of frames, at a time past every flight's end.
  const land = async () => {
    for (let i = 0; i < 4; i++) await new Promise((r) => setImmediate(r));
    frames.splice(0).forEach((fn) => fn(performance.now() + 1e6));
  };
  return { page, stack, land };
};

test('a toast poured in under Sliding lands held, so its CSS entrance never replays', async (t) => {
  const { stack, land } = pourPage(t);
  setMotionPrefs({ mode: 'slide' });
  t.after(() => setMotionPrefs({ mode: 'particles' }));
  stack.toast('Saved', 'ok');
  const toast = stack.children[0];
  assert.ok(toast.classList.contains(GENIE_DRIVEN_CLASS), 'hidden under its picture while it pours');
  await land();
  assert.ok(!toast.classList.contains(GENIE_DRIVEN_CLASS), 'shown as it lands');
  assert.ok(toast.classList.contains(GENIE_HOLD_CLASS), 'and still held: notifySlideIn has nothing to restart from');
});

test('a show\'s notice gives the hold back as it lands, and a leaving toast is never held', async (t) => {
  const { page, stack, land } = pourPage(t);
  setMotionPrefs({ mode: 'slide' });
  t.after(() => setMotionPrefs({ mode: 'particles' }));
  stack.toast('Found it', 'ok', { shine: true });
  stack.toast('Saved', 'ok');
  const [shine, plain] = stack.children;
  await land();
  assert.ok(!shine.classList.contains(GENIE_HOLD_CLASS), 'its notifyShine loop is not stilled');
  assert.ok(plain.classList.contains(GENIE_HOLD_CLASS));
  page.fire(2400);
  assert.ok(plain.classList.contains('notify-leaving'));
  assert.ok(!plain.classList.contains(GENIE_HOLD_CLASS), 'the exit a mode picked since would play is not stilled');
});
