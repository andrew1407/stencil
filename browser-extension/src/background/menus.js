// The menu persists across worker restarts but not an extension reload or a browser restart, which
// clear storage.session too; a wake rebuilds only when that marker is gone, so it never races the
// CTX probe's updates. The desktop-app items are revealed only when a URL scheme is configured.
import { getSettings } from '../lib/stencil.js';
import { MENU_ITEMS, STATIC_DESKTOP_ITEMS } from '../lib/menu/contextMenu.js';

const BUILT_KEY = 'stencil-menus-built';

// True while a rebuild may still wipe the menu; the CTX handler then waits on `menusReady`.
export let menusPending = false;
export let menusReady = Promise.resolve();

const track = (work) => {
  menusPending = true;
  const done = work.finally(() => { if (menusReady === done) menusPending = false; });
  menusReady = done;
  return done;
};

const rebuild = () => new Promise((resolve) => {
  chrome.contextMenus.removeAll(() => {
    for (const item of MENU_ITEMS) chrome.contextMenus.create(item, () => void chrome.runtime.lastError);
    console.info(`[stencil] context menu built: ${MENU_ITEMS.length} items`);
    syncDesktopMenuVisibility();
    Promise.resolve(chrome.storage.session.set({ [BUILT_KEY]: true })).catch(() => {}).then(resolve);
  });
});

// removeAll first: onInstalled and onStartup can both fire, and a second create is a duplicate id.
export const buildMenus = () => track(rebuild());

export const ensureMenus = () => track((async () => {
  let built = false;
  try { built = !!(await chrome.storage.session.get(BUILT_KEY))[BUILT_KEY]; } catch { /* rebuild */ }
  if (built) await syncDesktopMenuVisibility();
  else await rebuild();
})());

// Whether a desktop URL scheme is configured — gates the "Open in desktop app" menu items
// (they no-op without a scheme, so hide them). Cached for the synchronous CTX probe handler.
export let desktopSchemeSet = true;

// MENU.BG_DESKTOP is revealed by the right-click probe gated on this flag, so the loop below
// leaves it alone; the static image / video-frame items toggle on the scheme itself.
export const syncDesktopMenuVisibility = async () => {
  try { const { desktopScheme } = await getSettings(); desktopSchemeSet = !!desktopScheme; }
  catch { desktopSchemeSet = true; }
  for (const id of STATIC_DESKTOP_ITEMS)
    chrome.contextMenus.update(id, { visible: desktopSchemeSet }, () => void chrome.runtime.lastError);
};
