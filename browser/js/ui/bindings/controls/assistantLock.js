// Both assistant Settings items (the panel's and the context menu's) grey with why while a paired host's
// assistant answers here (contracts/pair/pair-contract.md §6c), so a click, the shortcut and
// stencil.openWindow all refuse; an open settings window closes. Desktop twin: ChatShare's lockSettings hook.
import { assistantLock, onSharedAssistant } from '../../../llm/chat/hostAssistant.js';

const SETTINGS_ITEMS = ['chat-settings-btn', 'ctx-assist-settings-btn'];

export const lockAssistantSettings = (doc = globalThis.document) => {
  const why = assistantLock();
  for (const id of SETTINGS_ITEMS) {
    const btn = doc?.getElementById?.(id);
    if (!btn) continue;
    btn.disabled = !!why;
    if (why) btn.dataset.disabledReason = why; else delete btn.dataset.disabledReason;
  }
  if (why) doc?.getElementById?.('chat-settings-overlay')?.__stencilModal?.close?.();
};

export const wireAssistantLock = (doc = globalThis.document) => onSharedAssistant(() => lockAssistantSettings(doc));
