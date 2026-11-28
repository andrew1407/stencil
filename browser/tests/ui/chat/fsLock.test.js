// The chat's fullscreen pin (js/ui/chat/fsLock.js): pinned by default; unpinned, a docked chat in fullscreen wears
// the autohide class and gives its insets back; a float disables the lock and is never unpinned.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { EVENTS } from '../../../js/eventBus/appBus.js';

const { wireChatFsLock, chatPinned } = await import('../../../js/ui/chat/fsLock.js');

test('the lock pins by default, unpins a docked chat in fullscreen only, and a float disables it', async (t) => {
  const handlers = {};
  const win = { addEventListener: (c, fn) => { (handlers[c] ??= []).push(fn); }, removeEventListener: (c, fn) => {
    handlers[c] = (handlers[c] ?? []).filter((f) => f !== fn); } };
  const doc = installDom({}, { window: win });
  t.after(() => doc.restore());
  const host = createStubElement('stencil-chat-panel');
  const btn = createStubElement('button');
  let dock = 'right', relayouts = 0;
  const unwire = wireChatFsLock({ host, btn, mode: () => dock, relayout: () => { relayouts++; } });
  const fire = (channel) => { for (const fn of handlers[channel] ?? []) fn({}); };
  const hides = () => host.classList.contains('chat-fs-autohide');

  assert.equal(chatPinned(), true);
  assert.equal(btn.getAttribute('aria-pressed'), 'true');
  btn.dispatch('click');
  assert.equal(chatPinned(), false);
  assert.ok(!hides(), 'outside fullscreen nothing hides');
  doc.body.classList.add('fullscreen-mode');
  fire(EVENTS.fullscreenChanged);
  assert.ok(hides(), 'in fullscreen the unpinned chat hides');
  assert.equal(relayouts, 1, 'its insets are re-announced');
  dock = 'float';
  fire(EVENTS.chatLayoutChanged);
  assert.ok(!hides() && btn.disabled, 'a float has no edge: the lock is disabled and nothing hides');
  assert.match(btn.dataset.disabledReason, /floating chat/, 'its tooltip says why');
  assert.match(btn.dataset.title, /^Hides in fullscreen/, 'over the title the pin still reads');
  assert.equal(btn.getAttribute('aria-pressed'), 'false');
  btn.dispatch('click');
  assert.equal(chatPinned(), false, 'a disabled lock ignores a click');
  dock = 'left';
  fire(EVENTS.chatLayoutChanged);
  assert.ok(hides() && !btn.disabled, 'docked again, it keeps the unpinned choice');
  assert.equal(btn.dataset.disabledReason, undefined, 'and the reason goes with the disable');
  btn.dispatch('click');
  assert.ok(!hides() && chatPinned(), 'pinned again, it stays beside the canvas');
  btn.dispatch('click');
  assert.ok(hides(), 'unpinned again');
  const { setFsEdgeReveal } = await import('../../../js/core/settings/fsReveal.js');
  setFsEdgeReveal(false);
  assert.ok(!hides() && btn.style.display === 'none', 'edges off: no lock, and the chat stays');
  setFsEdgeReveal(true);
  assert.ok(hides() && btn.style.display === '', 'back on: the lock and the choice return');
  unwire();
  assert.equal((handlers[EVENTS.fullscreenChanged] ?? []).length, 0, 'the unwire drops its subscriptions');
});
