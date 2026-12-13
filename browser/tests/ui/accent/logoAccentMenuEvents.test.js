// The logo's accent menu: the theme-instant latch is up before a swap starts, and an announced accent change
// re-marks an open list. Its CSS (the latch-keyed loop, the anchored motion) is in tests/ui/cssContracts/menus.test.js.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { rig, marked } from '../../helpers/logoAccentMenuRig.js';
import { themeSwap, THEME_INSTANT_CLASS } from '../../../js/ui/motion.js';
import { AccentController } from '../../../js/ui/accent/controller.js';

test('motion.js raises theme-instant BEFORE startViewTransition — the latch depends on it', () => {
  const { doc, htmlEl } = rig();
  let upAtStart = null;
  doc.startViewTransition = (update) => {
    upAtStart = htmlEl.classList.contains(THEME_INSTANT_CLASS);
    update();
    return { finished: new Promise(() => {}) };
  };
  themeSwap(() => {});
  assert.equal(upAtStart, true, 'the class must already be up when the swap\'s synthetic pointerleave lands');
});

// A logo click can cycle the preset with the list still open, so the controller announces the NEW value on
// window and an open menu re-marks on it; a closed one stops listening (user report).
test('an accent change announced while the menu shows moves the ✓; a closed menu ignores it', () => {
  const { wrap, menu, win, doc } = rig();
  wrap.dispatch('contextmenu', { preventDefault: () => {} });
  assert.deepEqual(marked(menu), ['violet']);
  win.dispatch('stencil:accent-changed', { detail: 'aqua' });
  assert.deepEqual(marked(menu), ['aqua'], 'the mark follows the announced preset, not the stale app.accent');
  win.dispatch('stencil:accent-changed', { detail: '#123456' });
  assert.deepEqual(marked(menu), [], 'a custom colour marks no preset row');
  win.dispatch('stencil:accent-changed', { detail: 'brown' });
  assert.deepEqual(marked(menu), ['brown']);
  // Closed: the listener is gone, so a later change touches nothing.
  doc.dispatch('keydown', { key: 'Escape' });
  win.dispatch('stencil:accent-changed', { detail: 'pink' });
  assert.deepEqual(marked(menu), ['brown'], 'no re-mark after close');
});

test('the controller announces every accent it paints: a preset and a custom colour alike', () => {
  const { wrap, menu, win, doc } = rig();
  doc.head = doc.createElement('head');   // the favicon is re-drawn with the accent
  win.dispatchEvent = (e) => { win.dispatch(e.type, { detail: e.detail }); return true; };
  const controller = new AccentController({ tabs: { broadcastAccent() {} } });
  wrap.dispatch('contextmenu', { preventDefault: () => {} });
  controller.setAccent('aqua');
  assert.deepEqual(marked(menu), ['aqua'], 'setAccent announces the new preset');
  controller.setCustomAccent('#123456');
  assert.deepEqual(marked(menu), [], 'setCustomAccent announces the custom colour');
});
