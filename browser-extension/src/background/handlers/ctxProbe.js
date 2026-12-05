// Records what the ctxTarget probe resolved under the cursor and relabels/reveals the menu
// groups that depend on it. Everything here is synchronous, since the native menu is opening,
// except a cold worker's first pin relabel, which waits for the pins cache's first read, and
// an update that lands while the menu is being rebuilt, which waits for the rebuild.
import { MENU, menuVisibilityFor, DYNAMIC_ITEMS, PREVIEW_ITEMS, pinItemTitle } from '../../lib/menu/contextMenu.js';
import { isPinnedIn, siteOf } from '../../lib/prefs/pins.js';
import { MSG } from '../../lib/messages.js';
import { recordProbe, pinsCache, pinsLoaded, pinsReady } from '../tabState.js';
import { desktopSchemeSet, menusPending, menusReady } from '../menus.js';

// The probe's dwell (ctxTarget.js DWELL_MS): a resting pointer reports this long before the click.
export const PIN_CACHE_WAIT_MS = 150;

const updateMenus = (data, site) => {
  // Reveal dynamic background/link items only when the probe found a plain image URL
  // (<img>/<video> use native-context items instead) — never an empty submenu.
  const { bg: showBg, preview: showPreview } = menuVisibilityFor(data);
  for (const id of DYNAMIC_ITEMS)
    chrome.contextMenus.update(id, { visible: showBg }, () => void chrome.runtime.lastError);
  // The background "Open in desktop app" item needs BOTH a background under the cursor AND a
  // configured scheme (unlike the rest of the bg group, which only needs the background).
  chrome.contextMenus.update(MENU.BG_DESKTOP, { visible: showBg && desktopSchemeSet }, () => void chrome.runtime.lastError);
  // Reveal the video Preview submenu only when the probed <video> has a poster —
  // otherwise its actions would be silent no-ops.
  for (const id of PREVIEW_ITEMS)
    chrome.contextMenus.update(id, { visible: showPreview }, () => void chrome.runtime.lastError);
  // Relabel the pin item SYNCHRONOUSLY off the in-memory pins cache — an awaited storage
  // read loses the race against the native menu appearing.
  const relabel = (id, source, kind) => {
    if (!source) return;
    chrome.contextMenus.update(id, { title: pinItemTitle(isPinnedIn(pinsCache, site, source), kind) },
      () => void chrome.runtime.lastError);
  };
  const relabelAll = () => {
    relabel(MENU.PIN, data && data.imgUrl, 'image');
    relabel(MENU.BG_PIN, data && !data.video && data.url, 'image');
    relabel(MENU.FRAME_PIN, data && data.video && (data.videoUrl || data.poster), 'video');
  };
  if (pinsLoaded) relabelAll();
  else Promise.race([pinsReady, new Promise((r) => setTimeout(r, PIN_CACHE_WAIT_MS))]).then(relabelAll);
};

export const ctxProbeHandlers = {
  [MSG.CTX]: (msg, sender) => {
    const tabId = sender.tab?.id;
    if (tabId == null) return;
    const data = msg.data;
    recordProbe(tabId, {
      // The video context lets the click handler recapture in-page.
      video: data && data.video
        ? { frameId: sender.frameId, point: msg.point || null, rect: data.rect || null, dpr: data.dpr || 1, posterShown: !!data.posterShown }
        : null,
      // A tainted (cross-origin) video has no ready frame here — record nothing and let the
      // click handler capture its CURRENT frame instead.
      target: (data && data.video && !data.url) ? null : (data || null),
      // The poster (preview image) the probe saw, if any — drives the Preview submenu.
      poster: (data && data.poster) ? data.poster : '',
    });
    const site = siteOf(sender.tab?.url || '');
    if (menusPending) menusReady.then(() => updateMenus(data, site));
    else updateMenus(data, site);
  },
};
