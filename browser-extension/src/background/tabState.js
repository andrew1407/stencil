// What the ctxTarget probe last resolved, per tab, plus the pins cache the probe reads
// synchronously to relabel Pin ↔ Unpin before the native menu appears.
import { loadPins, PINS_KEY } from '../lib/prefs/pins.js';

// What the probe last resolved under the cursor, per tab: info.srcUrl is absent for a
// background and wrong for a <video> (its media file, not the captured frame).
export const lastTargetByTab = new Map();
// Last right-click <video> target, per tab: { frameId, point, rect, dpr }. Lets the
// click handler recapture in-page and screenshot-crop the right rect for tainted media.
export const lastVideoByTab = new Map();
// Poster URL of the last right-clicked <video>, per tab — drives the Preview submenu.
export const lastPosterByTab = new Map();

// The context-menu probe relabels Pin ↔ Unpin SYNCHRONOUSLY to beat the native menu
// appearing, so it reads this cache instead of awaiting loadPins().
export let pinsCache = [];
export let pinsLoaded = false;
// A change event that lands first is newer than this start-up read, so the read yields to it.
export const pinsReady = (async () => {
  try { const pins = await loadPins(); if (!pinsLoaded) pinsCache = pins; } catch { /* keep the last snapshot */ }
  pinsLoaded = true;
})();
chrome.storage.onChanged.addListener((changes, area) => {
  if (area !== 'local' || !changes[PINS_KEY]) return;
  pinsCache = Array.isArray(changes[PINS_KEY].newValue) ? changes[PINS_KEY].newValue : [];
  pinsLoaded = true;
});

// The maps die with a sleeping worker, so each probe is mirrored into storage.session, where a
// click that wakes a fresh worker finds it. A captured frame is left out: the click recaptures it.
const SESSION_PREFIX = 'stencil-ctx-';
const sessionKey = (tabId) => SESSION_PREFIX + tabId;
// Characters a mirrored field may hold: a URL fits, an inline picture past it stays in the maps only.
const MIRROR_TEXT_MAX = 65536;
const fits = (v) => typeof v !== 'string' || v.length <= MIRROR_TEXT_MAX;

export const recordProbe = (tabId, { target = null, video = null, poster = '' }) => {
  lastTargetByTab.set(tabId, target);
  lastVideoByTab.set(tabId, video);
  lastPosterByTab.set(tabId, poster);
  const frameless = target && target.video && String(target.url || '').startsWith('data:') ? { ...target, url: undefined } : target;
  const kept = frameless && Object.fromEntries(Object.entries(frameless).filter(([, v]) => fits(v)));
  try { Promise.resolve(chrome.storage.session.set({ [sessionKey(tabId)]: { target: kept, video, poster: fits(poster) ? poster : '' } })).catch(() => {}); }
  catch { /* no session storage */ }
};

export const probeFor = async (tabId) => {
  if (tabId == null) return { target: null, video: null, poster: '' };
  if (lastTargetByTab.has(tabId) || lastVideoByTab.has(tabId) || lastPosterByTab.has(tabId)) {
    return { target: lastTargetByTab.get(tabId) ?? null, video: lastVideoByTab.get(tabId) ?? null, poster: lastPosterByTab.get(tabId) || '' };
  }
  try {
    const rec = (await chrome.storage.session.get(sessionKey(tabId)))[sessionKey(tabId)];
    if (rec) return { target: rec.target ?? null, video: rec.video ?? null, poster: rec.poster || '' };
  } catch { /* nothing kept */ }
  return { target: null, video: null, poster: '' };
};

chrome.tabs.onRemoved.addListener((tabId) => {
  lastTargetByTab.delete(tabId);
  lastVideoByTab.delete(tabId);
  lastPosterByTab.delete(tabId);
  try { Promise.resolve(chrome.storage.session.remove(sessionKey(tabId))).catch(() => {}); } catch { /* none kept */ }
});
