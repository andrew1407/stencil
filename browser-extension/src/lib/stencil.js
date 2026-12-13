// Shared extension helpers; service-worker-safe (no FileReader / DOM).
import { mountStencilModal, MODAL_FILES } from './drop/overlay.js';
import { executeWithKit } from './pageKit/inject.js';
import { loadShellTheme } from './prefs/shellTheme.js';
import { MSG } from './messages.js';
import { editorOriginPattern } from './prefs/settings.js';

export {
  DEFAULT_EDITOR_URL, DEFAULT_PAGE, editorOriginPattern, getSettings, originPattern, setSettings,
} from './prefs/settings.js';
export {
  blobToDataUrl, fetchAsDataUrl, filenameFromUrl, guessMime, isImageDataUrl,
} from './image/data.js';
export {
  MAX_PAYLOAD, buildHandoff, buildLaunchUrl, launchEditorModal, openEditorTab,
} from './menu/editorLaunch.js';

// Selecting a tab in a background window leaves it hidden, hence the second call.
export const focusTab = async (tab) => {
  await chrome.tabs.update(tab.id, { active: true });
  if (tab.windowId != null) await chrome.windows.update(tab.windowId, { focused: true });
};

// False = no open editor tab took it; the caller opens a fresh tab.
export const resumeInOpenEditor = async ({ source, name }) => {
  const pattern = await editorOriginPattern();
  if (!pattern) return false;
  try {
    const [tab] = await chrome.tabs.query({ url: [pattern] });
    if (!tab || tab.id == null) return false;
    await focusTab(tab);
    // Throws when no editorBridge is listening (a tab we could not inject).
    await chrome.tabs.sendMessage(tab.id, { type: MSG.EDITOR_SWITCH, source, name });
    return true;
  } catch {
    return false;
  }
};


// One session entry per launch, named by the nonce in the crop page's `?k=`: two launches never
// share it, and the page removes it once read.
export const CROP_KEY_PREFIX = 'stencil-crop:';
// ms an unread entry is kept (its page never opened); swept by the next launch.
const CROP_ENTRY_TTL_MS = 60_000;
// Unread entries kept at once, the new one included: a page asking in a loop cannot fill the session area.
const CROP_PENDING_MAX = 3;

// Only the crop entries are read: the session store also holds other features' values.
const sweepStaleCrops = async (now) => {
  try {
    const session = chrome.storage.session;
    const all = typeof session.getKeys === 'function' ? null : await session.get(null);
    const crops = (all ? Object.keys(all) : await session.getKeys()).filter((k) => k.startsWith(CROP_KEY_PREFIX));
    if (!crops.length) return;
    const entries = all || await session.get(crops);
    const fresh = crops.filter((k) => now - (entries[k]?.t || 0) < CROP_ENTRY_TTL_MS).sort((a, b) => entries[b].t - entries[a].t);
    const kept = new Set(fresh.slice(0, CROP_PENDING_MAX - 1));
    const gone = crops.filter((k) => !kept.has(k));
    if (gone.length) await session.remove(gone);
  } catch { /* the set below reports a storage that does not answer */ }
};

// Falls back to a real tab when the modal cannot be injected or the frame is CSP-blocked. A
// refused `set` (over quota) still opens the page, with `?error=` saying why it has no image.
export const launchCrop = async ({ src, source, resource, tabId }) => {
  const nonce = crypto.randomUUID();
  const params = new URLSearchParams({ k: nonce });
  const now = Date.now();
  await sweepStaleCrops(now);
  try {
    await chrome.storage.session.set({ [CROP_KEY_PREFIX + nonce]: { src, source: source || '', resource: resource || '', t: now } });
  } catch (err) {
    params.set('error', err?.message || String(err));
  }
  const url = `${chrome.runtime.getURL('src/crop/crop.html')}?${params}`;
  if (tabId == null) return chrome.tabs.create({ url });
  try {
    // The 8000 ms watchdog only catches a CSP-blocked frame; a short one would close a
    // working modal mid-load and re-open the crop page in a tab.
    await executeWithKit({
      files: MODAL_FILES, target: { tabId }, world: 'ISOLATED', func: mountStencilModal, args: [url, 'Quick crop', 8000, await loadShellTheme()]
    });
  } catch {
    return chrome.tabs.create({ url });
  }
};

// The crop page's side: the launch's entry, read once and removed.
export const takeCropHandoff = async (search) => {
  const params = new URLSearchParams(search);
  const key = params.get('k') ? CROP_KEY_PREFIX + params.get('k') : '';
  let entry = {};
  if (key) {
    try {
      entry = (await chrome.storage.session.get(key))[key] || {};
      await chrome.storage.session.remove(key);
    } catch { /* no entry → the page says there is no image */ }
  }
  return {
    src: entry.src || '',
    source: entry.source || '',
    resource: entry.resource || '',
    error: params.get('error') || '',
  };
};
