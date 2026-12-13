// Popups over the chat panel (js/ui/chat/view.js): a menu is announced on both edges and the
// jump pills stand down, the composer menu included. Every popup's level is a CSS row (tests/ui/cssContracts/chat-composer.test.js).
import { test } from 'node:test';
import assert from 'node:assert';
import { wireBothSurfaces, rowEl, rightClick, openRowMenu, clickRowItem } from '../../../helpers/chatSurfacesRig.js';
import { CHAT_POPUP_EVENT, chatPopupOpen, chatRowMenuOpen } from '../../../../js/ui/chat/row/chatRowMenu.js';
import { assistantItemHtml } from '../../../../js/ui/ctx/assistantItem.js';
import { subscribe } from '../../../../js/eventBus/appBus.js';

// Both surfaces wired, one settled row in the log, and the panel transcript scrolled mid-way.
const scrolledSurfaces = async () => {
  const s = await wireBothSurfaces();
  const row = s.session.appendChatRow({ role: 'assistant', text: 'hello' });
  Object.assign(s.panel.transcript, { scrollTop: 50, scrollHeight: 500, clientHeight: 200 });
  s.panel.transcript.fire('scroll');
  const jumps = s.doc.getElementById('chat-jumps');
  const pills = () => ['can-up', 'can-down'].filter((c) => jumps.classList.contains(c));
  const heard = [];
  subscribe(CHAT_POPUP_EVENT, () => heard.push([chatPopupOpen(), chatRowMenuOpen()]));
  return { ...s, row, pills, heard };
};

test('a chat popup is announced on BOTH edges, and the pills stand down while it is open', async () => {
  const s = await scrolledSurfaces();
  assert.strictEqual(chatPopupOpen(), false, 'nothing open to begin with');
  assert.deepStrictEqual(s.pills(), ['can-up', 'can-down']);
  rightClick(s.panel.transcript, rowEl(s.panel.transcript, s.row.id));
  // Announced once the menu is live, and on close only after it reads closed.
  assert.deepStrictEqual(s.heard, [[true, true]], 'the open path announces after the menu is live');
  assert.deepStrictEqual(s.pills(), [], 'an open popup stands BOTH pills down');
  clickRowItem(openRowMenu(), 'Insert into prompt');
  assert.deepStrictEqual(s.heard, [[true, true], [false, false]], 'closed state is visible before the event fires');
  assert.deepStrictEqual(s.pills(), ['can-up', 'can-down'], 'nothing latches: the scroll position decides again');
});

test('the flyout shares the one menu, so its menu moves the panel pills too', async () => {
  const s = await scrolledSurfaces();
  rightClick(s.flyout.transcript, rowEl(s.flyout.transcript, s.row.id));
  assert.deepStrictEqual(s.pills(), [], 'a menu opened in the flyout stands the panel pills down');
  assert.strictEqual(s.flyout.el._keepOpen(), true, 'the flyout consults the same state');
  rightClick(s.panel.transcript, rowEl(s.panel.transcript, s.row.id));
  const menus = s.doc.body.children.filter((c) => c.classList.contains('chat-row-menu'));
  assert.strictEqual(menus.length, 1, 'one menu app-wide: the panel\'s replaces the flyout\'s');
  clickRowItem(menus[0], 'Insert into prompt');
  assert.strictEqual(chatRowMenuOpen(), false);
  assert.ok(!assistantItemHtml().includes('chat-jumps'), 'the flyout has no pills of its own');
});

// The composer's "…" menu pops upward from its own wrap, the panel-scoped context it outranks the pills in:
// tests/ui/cssContracts/chat-composer.test.js.

test('the composer menu joins the popup accounting on both edges', async () => {
  const s = await scrolledSurfaces();
  for (const prefix of ['chat', 'ctx-assist']) {
    const btn = s.doc.getElementById(`${prefix}-more-btn`);
    const menu = s.doc.getElementById(`${prefix}-more-menu`);
    const item = menu.querySelector('.chat-more-item');
    // Every close path — item click, outside pointerdown, Escape — rides the same toggle.
    for (const close of [() => item.fire('click'), () => s.doc.fire('pointerdown', { target: s.doc.body }),
      () => s.doc.fire('keydown', { key: 'Escape' })]) {
      s.heard.length = 0;
      btn.fire('click');
      assert.deepStrictEqual([menu.hidden, s.heard, s.pills()], [false, [[true, false]], []], `${prefix}: open is announced`);
      close();
      assert.deepStrictEqual([menu.hidden, s.heard.at(-1), s.pills()], [true, [false, false], ['can-up', 'can-down']],
        `${prefix}: so is every close`);
    }
    btn.fire('click');
    btn.fire('click');
    assert.strictEqual(menu.hidden, true, `${prefix}: the button toggles through the same path`);
    assert.strictEqual(chatPopupOpen(), false);
  }
});

// The audit of every popup that can cover the chat panel (each declares a level that clears the pills, and
// cards/chips stay flow content) is CSS: tests/ui/cssContracts/chat-composer.test.js.
