// An unpinned fullscreen chat away at its edge is inert (js/ui/fullscreen/zones.js): no focus, no tab stop, no screen
// reader reach while hidden. Its reveal lifts it and going away puts it back; the composer hotkey (toggleChat) brings
// it in first and then focuses the composer. While the composer has the focus the pointer leaving never takes it.
// Desktop twin: MainWindow.fullscreenChat.gui.cpp.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { createFsPanels } from '../../../js/ui/fullscreen/panels.js';
import { revealAwayChat, wireFsZones } from '../../../js/ui/fullscreen/zones.js';
import { hotkeyActions } from '../../../js/ui/bindings/keys/hotkeyActions.js';
import { FOLD_DUST_OUT_MS } from '../../../js/ui/motion.js';

const settle = (t) => { t.mock.timers.tick(400); t.mock.timers.tick(FOLD_DUST_OUT_MS * 4); };

const setup = (t, { unpinned = true } = {}) => {
  const doc = installDom({ autoCreateById: true });
  doc.getElementById('fs-selection-panel').style.display = 'none';
  const seen = [];
  const had = globalThis.MutationObserver;
  globalThis.MutationObserver = class { constructor(fn) { seen.push(fn); } observe() {} disconnect() {} };
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const chat = createStubElement('stencil-chat-panel');
  chat.classList.add('chat-open', 'chat-dock-left', ...(unpinned ? ['chat-fs-autohide'] : []));
  // The composer records whether the chat could take focus at the moment it was asked to.
  const input = createStubElement('textarea', { focus() { input.focusedInert = chat.inert; input.focused = true; } });
  chat.querySelector = (sel) => (sel === '#chat-input' ? input : null);
  const dust = () => true;
  const panels = createFsPanels({
    fsControlsPanel: doc.getElementById('fs-controls-panel'), fsPointsPanel: doc.getElementById('fs-points-panel'), dust,
  });
  const { dispose } = wireFsZones({ el: (id) => doc.getElementById(id), panels, chat, dust });
  t.after(() => { dispose(); globalThis.MutationObserver = had; doc.restore(); });
  const changed = () => seen.forEach((fn) => fn([]));
  return { doc, chat, input, changed, dispose, band: doc.getElementById('fs-left-trigger') };
};

test('away and unpinned the chat is inert; its band lifts that and going away puts it back', (t) => {
  const { chat, band } = setup(t);
  assert.equal(chat.inert, true, 'away at its edge nothing reaches into it');
  band.dispatch('mouseenter');
  assert.equal(chat.inert, false, 'revealed, it can take focus');
  band.dispatch('mouseleave');
  settle(t);
  assert.equal(chat.inert, true, 'gone again, inert again');
});

test('while its composer has the focus the pointer leaving keeps the chat; it goes once the focus does', (t) => {
  const { chat, input, band } = setup(t);
  band.dispatch('mouseenter');
  document.activeElement = input;
  band.dispatch('mouseleave');
  settle(t);
  settle(t);
  assert.ok(chat.classList.contains('fs-panel-visible'), 'typing, it stays though the pointer left');
  assert.equal(chat.inert, false, 'and stays reachable');
  document.activeElement = null;
  settle(t);
  assert.ok(!chat.classList.contains('fs-panel-visible'), 'the focus gone, it slides away');
  assert.equal(chat.inert, true, 'away, inert again');
});

test('a pinned chat, a closed one and one outside fullscreen are never inert', (t) => {
  const { chat, changed } = setup(t, { unpinned: false });
  assert.equal(chat.inert, false);
  chat.classList.add('chat-fs-autohide');
  changed();
  assert.equal(chat.inert, false, 'unpinned under the pointer or just opened, it is on screen');
  chat.classList.remove('chat-fs-autohide');
  changed();
  chat.classList.add('chat-fs-autohide');
  changed();
  assert.equal(chat.inert, true, 'unpinned with the pointer elsewhere, it is away');
  chat.classList.remove('chat-open');
  changed();
  assert.equal(chat.inert, false, 'closed, nothing to keep out');
  chat.classList.add('chat-open');
  chat.classList.remove('chat-fs-autohide');
  changed();
  assert.equal(chat.inert, false, 'pinned again (or fullscreen left), it is ordinary');
});

test('the composer hotkey brings an away chat in first, then focuses the composer', (t) => {
  const { doc, chat, input } = setup(t);
  const btn = doc.getElementById('chat-btn');
  let clicks = 0;
  btn.click = () => { clicks++; };
  const app = {};
  hotkeyActions(app).HK_HANDLERS.toggleChat();
  assert.equal(clicks, 0, 'it did not close the open chat');
  assert.ok(chat.classList.contains('fs-panel-visible'), 'the chat came in');
  assert.ok(input.focused && input.focusedInert === false, 'and the composer took focus once it could');
  hotkeyActions(app).HK_HANDLERS.toggleChat();
  assert.equal(clicks, 1, 'on screen already, the press is the plain toggle');
});

test('a pinned chat leaves the hotkey to the plain toggle, and a disposed wiring reveals nothing', (t) => {
  const { dispose } = setup(t, { unpinned: false });
  assert.equal(revealAwayChat(), false);
  dispose();
  assert.equal(revealAwayChat(), false);
});
