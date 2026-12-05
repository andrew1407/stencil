// Injection into already-open tabs, the SCRIPT_SETS registration pass, and the settings keys
// that re-run it.
import { getSettings, originPattern } from '../lib/stencil.js';
import { syncDesktopMenuVisibility } from './menus.js';
import { PAGE_KIT_FILE } from '../lib/pageKit/inject.js';

// Declared/registered content scripts only inject into pages loaded AFTER
// install/update/registration — this covers the tabs already open.
const injectIntoOpenTabs = async (urlPatterns, scripts, { allFrames = false } = {}) => {
  try {
    const tabs = await chrome.tabs.query({ url: urlPatterns });
    for (const tab of tabs) {
      if (tab.id == null) continue;
      for (const s of scripts) {
        chrome.scripting.executeScript({
          target: { tabId: tab.id, ...(allFrames ? { allFrames: true } : {}) },
          ...(s.world ? { world: s.world } : {}),
          files: s.files || [s.file],
        }).catch(() => { /* restricted page / no access — ignore */ });
      }
    }
  } catch {
    /* ignore */
  }
};

// The probe's files in run order, as manifest.json's content_scripts entry lists them.
// orphan.js first: each ISOLATED script that binds listeners claims its guard through it; the
// page kit before the resolver that uses it.
const ORPHAN_FILE = 'src/content/orphan.js';
export const CTX_PROBE_FILES = [ORPHAN_FILE, PAGE_KIT_FILE, 'src/content/ctxResolve.js', 'src/content/ctxTarget.js'];

// Inject the probe into already-open http(s) tabs, so the menu works without
// reloading every tab. The probe guards against binding twice (see ctxTarget.js).
export const injectProbeIntoOpenTabs = () =>
  injectIntoOpenTabs(['http://*/*', 'https://*/*'], [{ files: CTX_PROBE_FILES }], { allFrames: true });

// Three sets, registered the same way: the editor bridge, the opt-in page API
// (window.stencil), and the editor page API (stencil.extension). `matches` = null unregisters.
const BRIDGE_ID = 'stencil-editor-bridge';
const BRIDGE_FILE = 'src/content/editorBridge.js';
const HTTP_PATTERNS = ['http://*/*', 'https://*/*'];
// One MAIN-world entry, run in this order and sharing one scope: window.stencil's four parts.
export const PAGE_API_MAIN_FILES = ['pageApiMedia', 'pageApiScan', 'pageApiHighlight', 'pageApiMain']
  .map((name) => `src/content/${name}.js`);

const SCRIPT_SETS = [
  {
    key: 'bridge',
    label: 'editor bridge',
    scripts: [{ id: BRIDGE_ID, files: [ORPHAN_FILE, BRIDGE_FILE], runAt: 'document_start' }],
    matches: ({ pattern }) => (pattern ? [pattern] : null),
  },
  {
    key: 'pageApi',
    label: 'page API',
    scripts: [
      { id: 'stencil-page-bridge', files: [ORPHAN_FILE, 'src/content/pageApiBridge.js'], world: 'ISOLATED', runAt: 'document_start' },
      { id: 'stencil-page-main', files: PAGE_API_MAIN_FILES, world: 'MAIN', runAt: 'document_idle' },
    ],
    // Registered for every page; only http(s) tabs can be injected into after the fact.
    openTabs: HTTP_PATTERNS,
    matches: ({ settings }) => (settings.exposeWindowStencil ? ['<all_urls>'] : null),
  },
  {
    key: 'editorApi',
    label: 'editor page API',
    scripts: [{ id: 'stencil-editor-api-main', file: 'src/content/editorApiMain.js', world: 'MAIN', runAt: 'document_idle' }],
    matches: ({ settings, pattern }) => (settings.editorPageApi && pattern ? [pattern] : null),
  },
];

// Several triggers fire a pass concurrently; interleaved, a second register throws
// `Duplicate script ID`. Serialised, one at a time.
let registrationQueue = Promise.resolve();
const serializeRegistration = (fn) => {
  const next = registrationQueue.then(fn, fn);   // run even if the previous pass rejected
  registrationQueue = next.catch(() => { /* keep the chain alive */ });
  return next;
};

const registeredScripts = async () => {
  try { return new Map((await chrome.scripting.getRegisteredContentScripts()).map((s) => [s.id, s])); }
  catch { return new Map(); }
};
const sameRegistration = (have, want) => !!have
  && ['js', 'matches', 'runAt', 'allFrames'].every((k) => JSON.stringify(have[k]) === JSON.stringify(want[k]))
  && (have.world || 'ISOLATED') === (want.world || 'ISOLATED');

// A registration that already matches is left alone, so a page loading during a wake is never
// in a gap with no script; a changed one is updated in place, a missing one registered.
const ensureContentScript = async (script, label, registered) => {
  const have = registered.get(script.id);
  if (sameRegistration(have, script)) return;
  try {
    await (have ? chrome.scripting.updateContentScripts([script]) : chrome.scripting.registerContentScripts([script]));
  } catch (e) {
    try {
      try { await chrome.scripting.unregisterContentScripts({ ids: [script.id] }); } catch { /* not registered */ }
      await chrome.scripting.registerContentScripts([script]);
    } catch (again) {
      console.warn(`[stencil] could not register ${label}:`, again?.message || e?.message);
    }
  }
};

// ONE settings read, then every named set (un)registered and injected into open tabs — the
// read stays INSIDE the critical section, so a queued pass registers the CURRENT pattern.
export const setUpScripts = ({ keys, inject = true } = {}) => serializeRegistration(async () => {
  const settings = await getSettings();
  const ctx = { settings, pattern: originPattern(settings.editorUrl) };
  const sets = keys ? SCRIPT_SETS.filter((s) => keys.includes(s.key)) : SCRIPT_SETS;
  const registered = await registeredScripts();
  await Promise.all(sets.map(async (set) => {
    const matches = set.matches(ctx);
    if (!matches) {
      try { await chrome.scripting.unregisterContentScripts({ ids: set.scripts.map((s) => s.id) }); } catch { /* not registered */ }
      return;
    }
    await Promise.all(set.scripts.map((s) => ensureContentScript({
      id: s.id, js: s.files || [s.file], matches, runAt: s.runAt, allFrames: false, ...(s.world ? { world: s.world } : {}),
    }, set.label, registered)));
    if (inject === true || inject.includes(set.key)) await injectIntoOpenTabs(set.openTabs || matches, set.scripts);
  }));
});

// React to settings changes: re-scope the editor bridge/page APIs, collected into one pass
// so a change touching two sets is still a single settings read.
export const watchScriptSettings = () => chrome.storage.onChanged.addListener((changes, area) => {
  if (area !== 'sync') return;
  const keys = [];
  if (changes.editorUrl) keys.push('bridge');
  if (changes.editorUrl || changes.editorPageApi) keys.push('editorApi');
  if (changes.exposeWindowStencil) keys.push('pageApi');
  if (keys.length) setUpScripts({ keys });
  if (changes.desktopScheme) syncDesktopMenuVisibility();   // reveal/hide the desktop-app items
});
