// Background service worker: wiring only. Owns the right-click context menu (real <img>
// and CSS background-image via the probe, ctxTarget.js) and routes messages/clicks to
// the modules beside it.
import { applyAccentActionIcon, watchAccentActionIcon } from '../lib/control/actionIcon.js';
import { buildMenus, ensureMenus } from './menus.js';
import { injectProbeIntoOpenTabs, setUpScripts, watchScriptSettings } from './registrars.js';
import { resolveClickHandler } from './ctxActions.js';
import { pageApiHandlers } from './handlers/pageApi.js';
import { dropZoneHandlers } from './handlers/dropZones.js';
import { ctxProbeHandlers } from './handlers/ctxProbe.js';
import { editorModeHandlers } from './handlers/editorMode.js';
import { storeWriteHandlers } from './handlers/storeWrites.js';
import { lockContentAreas, pageStoreHandlers, watchPageStore } from './handlers/pageStore.js';
import { lockSessionKeyArea } from '../llm/sessionKey.js';
import { senderAdmitted } from './senderTrust.js';
import './tabState.js';   // per-tab probe state + the pins snapshot, kept fresh from storage

// A worker start (onInstalled/onStartup miss some) builds the menu only if it is gone.
ensureMenus();
watchScriptSettings();

const bootstrap = () => {
  buildMenus();
  injectProbeIntoOpenTabs();
  setUpScripts();
  applyAccentActionIcon();
};
chrome.runtime.onInstalled.addListener(bootstrap);
chrome.runtime.onStartup.addListener(bootstrap);

// Re-assert on every worker start too (onInstalled/onStartup miss some wakes); only the
// bridge also injects into open tabs.
setUpScripts({ inject: ['bridge'] });
lockSessionKeyArea();      // the anthropic session key stays out of every content script's reach
lockContentAreas();        // …and so do local and sync, which content scripts reach through the worker
watchPageStore();
applyAccentActionIcon();   // the skin's mark on the toolbar, or the badge in the saved accent
watchAccentActionIcon();   // …redrawn whenever the accent or the skin's mark changes

// One handler per message `type`: fire-and-forget ones return undefined (port closes);
// request/response ones are wrapped in `answers()` and return true, which this propagates.
const messageHandlers = {
  ...pageApiHandlers, ...dropZoneHandlers, ...ctxProbeHandlers, ...editorModeHandlers, ...storeWriteHandlers,
  ...pageStoreHandlers,
};

chrome.runtime.onMessage.addListener((msg, sender, sendResponse) => {
  const handler = msg && Object.hasOwn(messageHandlers, msg.type) ? messageHandlers[msg.type] : null;
  if (handler && senderAdmitted(msg.type, sender)) return handler(msg, sender, sendResponse);   // the return value gates the port
});

chrome.contextMenus.onClicked.addListener((info, tab) => resolveClickHandler(info)(info, tab, tab?.id));
