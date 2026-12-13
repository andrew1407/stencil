// The one road between a content script and chrome.storage: a read of the keys a page-side
// script may see, the page API's filter write, and each change to those keys pushed to the tabs.
// Content scripts never touch chrome.storage, so the LLM keys and server tokens beside these
// stay out of every page's reach.
import { MSG } from '../../lib/messages.js';
import { answers } from '../editorRelay.js';
import { PINS_KEY, siteOf } from '../../lib/prefs/pins.js';
import { LEDGER_KEY, originOf } from '../../lib/prefs/ledger.js';
import { FILTERS_KEY } from '../../lib/highlight/filterUi.js';
import { ACCENT_STORAGE_KEY } from '../../lib/highlight/color.js';
import { THEME_STORAGE_KEY, RESOLVED_STORAGE_KEY } from '../../lib/prefs/shellTheme.js';

export const CONTENT_KEYS = Object.freeze({
  local: Object.freeze([FILTERS_KEY, PINS_KEY, LEDGER_KEY, ACCENT_STORAGE_KEY, THEME_STORAGE_KEY, RESOLVED_STORAGE_KEY]),
  sync: Object.freeze(['highlightColor', 'editorPageApi', 'editorUrl']),
});

const visible = (area, keys) => keys.filter((k) => CONTENT_KEYS[area].includes(k));

// The present values of the asked keys a content script may see; any other key is left out.
export const readContentKeys = async (keys) => {
  const asked = Array.isArray(keys) ? keys.filter((k) => typeof k === 'string') : [];
  const out = {};
  for (const area of ['local', 'sync']) {
    const want = visible(area, asked);
    if (want.length) Object.assign(out, await chrome.storage[area].get(want));
  }
  return out;
};

// A page's filter write is the popup's shape and nothing more: known keys, bounded values.
const FORMATS_MAX = 32, FORMAT_MAX = 16;
const dim = (v) => (typeof v === 'number' && Number.isFinite(v) && v >= 0 ? v : null);
export const cleanFilters = (raw) => {
  const f = raw ?? {};   // nothing named is the defaults
  if (typeof f !== 'object' || Array.isArray(f)) return null;
  const out = {};
  for (const k of ['minW', 'maxW', 'minH', 'maxH']) out[k] = dim(f[k]);
  for (const k of ['includeImg', 'includeBg', 'includeVideo', 'includePosters', 'includeMeta']) out[k] = f[k] !== false;
  out.disabledFormats = (Array.isArray(f.disabledFormats) ? f.disabledFormats : [])
    .filter((x) => typeof x === 'string' && x.length <= FORMAT_MAX).slice(0, FORMATS_MAX);
  return out;
};

// The search is the popup's alone: the stored query and its regex flag survive a page's write.
const writePageFilters = async (filters) => {
  const clean = cleanFilters(filters);
  if (!clean) return;
  const kept = (await chrome.storage.local.get(FILTERS_KEY))[FILTERS_KEY] || {};
  const search = typeof kept.search === 'string' ? kept.search : '';
  await chrome.storage.local.set({ [FILTERS_KEY]: { search, regex: kept.regex === true, ...clean } });
};

export const pageStoreHandlers = {
  [MSG.STORE_READ]: answers(async (msg) => ({ ok: true, values: await readContentKeys(msg.keys) })),
  [MSG.PAGE_SET_FILTERS]: (msg) => { writePageFilters(msg.filters).catch(() => { /* storage gone */ }); },
};

// The content-visible part of one storage change, or null when it touches none of those keys.
export const contentChanges = (changes, area) => {
  if (!Object.hasOwn(CONTENT_KEYS, area)) return null;
  const keys = visible(area, Object.keys(changes || {}));
  return keys.length ? Object.fromEntries(keys.map((k) => [k, changes[k]])) : null;
};

// A tab's bridge keeps its own site's pins and opened entries alone, so only those are sent to it.
const ownRows = (change, keep) => ({ newValue: (Array.isArray(change.newValue) ? change.newValue : []).filter((e) => e && keep(e)) });
export const changesForTab = (changes, tabUrl) => {
  const site = siteOf(tabUrl);
  const out = { ...changes };
  if (out[PINS_KEY]) out[PINS_KEY] = ownRows(out[PINS_KEY], (e) => e.site === site);
  if (out[LEDGER_KEY]) out[LEDGER_KEY] = ownRows(out[LEDGER_KEY], (e) => originOf(e.resource) === site);
  return out;
};

// Every frame of every tab hears it; a tab with no listener refuses, and that refusal is dropped.
export const watchPageStore = () => chrome.storage.onChanged.addListener((changes, area) => {
  const kept = contentChanges(changes, area);
  if (!kept) return;
  const perSite = area === 'local' && (kept[PINS_KEY] || kept[LEDGER_KEY]);
  Promise.resolve(chrome.tabs.query({})).then((tabs) => {
    for (const tab of tabs || []) {
      const message = { type: MSG.STORE_CHANGED, area, changes: perSite ? changesForTab(kept, tab.url) : kept };
      try { Promise.resolve(chrome.tabs.sendMessage(tab.id, message)).catch(() => {}); } catch { /* tab gone */ }
    }
  }).catch(() => {});
});

// Pins local and sync storage to the extension's own pages and worker where Chrome allows it.
export const lockContentAreas = async () => {
  for (const area of ['local', 'sync']) {
    try { await chrome.storage[area]?.setAccessLevel?.({ accessLevel: 'TRUSTED_CONTEXTS' }); } catch { /* the default stands */ }
  }
};
