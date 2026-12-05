// The context menu's Assistant entry: gating + wiring (the flyout's chat is assistantChat.js).
import { isTouchLike, onWindowResize } from '../../utils.js';
import { subscribe, EVENTS } from '../../eventBus/appBus.js';
import { assistantItemHtml } from './assistantItem.js';
import { wireCtxAssistantChat } from './assistantChat.js';

export const wireCtxAssistant = (app, host) => {
  // The flyout is not a list of .ctx-items, so none of the "activate → closeMenu()"
  // wiring applies: typing, sending and executing a plan leave the menu open.
  let assistWired = false;
  // The phone/touch fallback: the chat panel continues the very same conversation.
  const openChatPanel = () => {
    if (typeof app?.chat?.open === 'function') app.chat.open();
    else document.getElementById('chat-btn')?.click();
  };

  // Runs on every open and on LLM-settings changes. Shown whatever the provider: with none,
  // the chat's own status says what is missing.
  const syncAssistant = () => {
    let item = host.menu.querySelector('#ctx-assist-menu');
    if (!item) {
    // Built directly above the script window's entry, and wired like the static parents.
      const anchor = host.menu.querySelector('#ctx-script') || host.menu.querySelector('#ctx-draw-toggle');
      if (anchor) anchor.insertAdjacentHTML('beforebegin', assistantItemHtml());
      else host.menu.insertAdjacentHTML('beforeend', assistantItemHtml());
      item = host.menu.querySelector('#ctx-assist-menu');
      const sub = item?.querySelector(':scope > .ctx-sub');
      if (item && sub) host.wireSubmenu(item, sub);
    }
    if (!item) return;
    item.style.display = '';
    if (!assistWired) { assistWired = true; wireCtxAssistantChat(app, host, openChatPanel); }
    // Plain (no flyout) on phones and coarse pointers (the app-wide touch rule, utils.js).
    const plain = isTouchLike();
    item.dataset.noSub = plain ? '1' : '0';
    item.classList.toggle('ctx-assist-plain', plain);
    if (plain && host.menu.querySelector('#ctx-assist-sub')?.classList.contains('ctx-sub-visible')) {
      host.closeAllSubs();
    }
  };
  subscribe(EVENTS.llmSettingsChanged, syncAssistant);
  // A resize while the menu is open re-evaluates the mode.
  onWindowResize(() => { if (host.menuIsOpen()) syncAssistant(); });
  syncAssistant();

  return { syncAssistant };
};
