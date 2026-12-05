// ── Injected controller capabilities (llm-contract.md §8) ───────────────────
// What each whitelisted op actually does on this surface: focus the page element, hand
// the image to the editor, attach it for analysis, list/scan another tab, pin, re-scan,
// open a URL, change the panel's own settings, clear the chat. The chat controller is
// built from them at the bottom and kept on `state.controller`.
import { fetchAsDataUrl, filenameFromUrl } from '../../lib/stencil.js';
import { highlightSourceOnTab } from '../../lib/highlight/hoverHighlight.js';
import { highlightColorValue } from '../../lib/highlight/color.js';
import { sourceOf, editableSrc } from '../../lib/image/model.js';
import { formatOfItem } from '../../lib/highlight/filters.js';
import { createLlmClient } from '../../llm/client.js';
import { withSessionKey } from '../../llm/settings.js';
import { createChatController } from '../../llm/chatController.js';
import { openPanelDialog } from '../editor/dialogShell.js';
import { MSG } from '../../lib/messages.js';
import { toLlmImage } from './shared.js';
import { createOpening } from './opening.js';

// `clearChat`'s in-panel confirm (dialogShell.js — the same yes/no shape as the
// editor-mode close confirm; click-away, Escape and Cancel all mean no).
const confirmClearChat = () => openPanelDialog({
  build: (finish) => {
    const title = document.createElement('div');
    title.className = 'dialog-title';
    title.textContent = 'Clear this conversation?';
    const what = document.createElement('div');
    what.className = 'dialog-note';
    what.textContent = 'The assistant asked to clear the chat. The transcript and its history go away.';
    const row = document.createElement('div');
    row.className = 'dialog-actions';
    const cancel = document.createElement('button');
    cancel.textContent = 'Cancel';
    cancel.addEventListener('click', () => finish(false));
    const ok = document.createElement('button');
    ok.className = 'primary';
    ok.textContent = 'Clear';
    ok.addEventListener('click', () => finish(true));
    row.append(cancel, ok);
    return [title, what, row];
  },
}).then((v) => v === true);

// The other tabs a plan may reach (§8 getTabs, scanTab) and the listing it rescans.
const createTabReach = ({ state, getItems, rescanPage }) => {
  // Gated at the SOURCE on the §8 opt-in, so a caller that forgets the check still gets nothing.
  const getTabs = async () => {
    if (!state.llmSettings || state.llmSettings.shareTabs !== true) return [];
    try {
      const res = await chrome.runtime.sendMessage({ type: MSG.SOURCE_TABS });
      return (res && res.ok && Array.isArray(res.tabs)) ? res.tabs : [];
    } catch {
      return [];
    }
  };

  // Items take popup.js scan()'s shaping — name, measured dims, per-row provenance (sourceTabId
  // + resource) — so focus/open/pin work on them unchanged.
  const scanTab = async (tabEntry) => {
    if (!tabEntry || typeof tabEntry.tabId !== 'number') return { ok: false, error: 'no such tab' };
    const res = await chrome.runtime.sendMessage({ type: MSG.SCAN_TAB, tabId: tabEntry.tabId });
    if (!res || !res.ok) return { ok: false, error: (res && res.error) || 'the scan failed' };
    const items = (res.images || []).map((it) => ({
      ...it,
      sourceTabId: res.tabId,
      resource: res.url || '',
      name: filenameFromUrl(it.kind === 'video' && it.videoUrl ? it.videoUrl : it.src, it.kind === 'video' ? 'video' : 'image'),
      measured: it.w > 0 && it.h > 0,
    }));
    state.workingScan = { tabId: res.tabId, url: res.url || '', title: tabEntry.title || '', items };
    return { ok: true, count: items.length, title: state.workingScan.title };
  };

  // §8 rescan refreshes the conversation's CURRENT listing: the swapped tab while a scanTab swap
  // is live, else the popup's own scan.
  const rescanListing = async () => {
    if (state.workingScan) return scanTab({ tabId: state.workingScan.tabId, title: state.workingScan.title });
    if (!rescanPage) return { ok: false, error: 're-scanning is not available on this surface' };
    await rescanPage();
    return { ok: true, count: (getItems() || []).length };
  };

  return { getTabs, scanTab, rescanListing };
};

export const createCapabilities = ({ getItems, getTabId, getPageUrl, openHere, pinEntry,
                                     unpinEntry, rescanPage, setTheme, setFilters, setAccent,
                                     cachedSettings, state }) => {
  // The target tab is the entry's own provenance (sourceTabId) when it has one — a scanTab'd
  // entry lives on that other tab.
  const focusImage = async (index, entry) => {
    const src = sourceOf(entry) || (entry && entry.src) || '';
    const tabId = (entry && entry.sourceTabId != null) ? entry.sourceTabId : getTabId();
    if (!src || tabId == null) return false;
    const color = await highlightColorValue(await cachedSettings());
    return highlightSourceOnTab(tabId, src, color);
  };

  const { openImage, openUrlImage } = createOpening({ getPageUrl, openHere, cachedSettings });
  const { getTabs, scanTab, rescanListing } = createTabReach({ state, getItems, rescanPage });

  // SVG rasterises to PNG here — the contract accepts png/jpeg/webp/gif only.
  const attachImage = async (index, entry) => {
    const src = editableSrc(entry);
    if (!src) {
      throw new Error(entry && entry.kind === 'video'
        ? 'this video has no captured frame yet — play it on the page, then rescan (or drop the video onto the chat to sample frames)'
        : 'no fetchable image source');
    }
    const dataUrl = await fetchAsDataUrl(src, { pageUrl: (entry && entry.resource) || getPageUrl() });
    return toLlmImage({ dataUrl, width: (entry && entry.w) || 0, height: (entry && entry.h) || 0 });
  };

  // `pin`: popup.js's own pin path when injected (persists + re-sorts the list).
  // Entries from a scanTab'd working set pin by their own site (rowResource).
  const pinImage = async (index, entry) => {
    if (!pinEntry) throw new Error('pinning is not available on this surface');
    if (!entry) throw new Error('no such listing entry');
    await pinEntry(entry);
  };

  // `unpin` (§8): the same path in reverse — local pins only, like the row's Unpin.
  const unpinImage = async (index, entry) => {
    if (!unpinEntry) throw new Error('unpinning is not available on this surface');
    if (!entry) throw new Error('no such listing entry');
    await unpinEntry(entry);
  };

  state.controller = createChatController({
    getClient: async () => createLlmClient({ settings: await withSessionKey(state.llmSettings) }),
    // The working set: the scanTab'd tab's images while a swap is live, else the
    // popup's live scan items (contract §8).
    getListing: () => (state.workingScan ? state.workingScan.items : (getItems() || [])),
    formatOfItem,
    focusImage,
    openImage,
    attachImage,
    pageUrl: () => (state.workingScan ? state.workingScan.url : (getPageUrl() || '')),
    getTabs,
    scanTab,
    pinImage,
    unpinImage,
    rescan: rescanListing,
    openUrlImage,
    // §8: the host wires these to its own controls, so a plan changing the theme, the accent or
    // the filters goes through the very same path a click does.
    setTheme: setTheme ? async (mode) => setTheme(mode) : undefined,
    setFilters: setFilters ? async (patch) => setFilters(patch) : undefined,
    setAccent: setAccent ? async (action) => setAccent(action) : undefined,
    // §10 clearChat (deferred by the controller to the end of the turn): confirm
    // in-panel; on Yes the wipe waits until this turn has rendered.
    clearChat: async () => {
      const ok = await confirmClearChat();
      if (ok) state.wipeAfterTurn = true;
      return ok;
    },
  });

  return { attachImage, pinImage, unpinImage };
};
