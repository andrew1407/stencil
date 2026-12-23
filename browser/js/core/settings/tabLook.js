// Where the look settings are kept: this tab's own in sessionStorage, over the browser-wide ones in localStorage a
// new tab starts from. "Sync visuals across tabs", off by default, lets the tabs follow each other (ui/bindings/lookFollow.js).
// Desktop twin: io/fileStore.hpp Settings::syncVisuals.
export const LOOK_SYNC_KEY = 'drawingApp_syncLook';
export const TAB_LOOK_KEY = 'drawingApp_tabLook';
// What the tabs share that no setting stores by itself: the custom accent and the drawing defaults.
export const SHARED_LOOK_KEY = 'drawingApp_sharedLook';
export const LOOK_KEYS = Object.freeze(['drawingApp_theme', 'drawingApp_accent', 'drawingApp_skin', 'drawingApp_motion',
  'drawingApp_fsEdgeReveal', 'drawingApp_toolbarLayout']);
export const DRAWING_LOOK = Object.freeze(['color', 'pointColor', 'thickness', 'pointSize', 'style', 'defaultFillColor',
  'selGlowColor', 'hoverRingColor', 'focusRingColor', 'holdDrawDelay']);

const ls = () => (typeof localStorage !== 'undefined' ? localStorage : null);
const ss = () => (typeof sessionStorage !== 'undefined' ? sessionStorage : null);
const readRecord = (storage, key) => {
  try {
    const rec = JSON.parse(storage()?.getItem(key) || 'null');
    return rec && typeof rec === 'object' ? rec : null;
  } catch { return null; }
};

export const lookSynced = () => { try { return ls()?.getItem(LOOK_SYNC_KEY) === '1'; } catch { return false; } };

// null until this tab holds its own look (pinLook), or where sessionStorage is blocked.
const pins = () => readRecord(ss, TAB_LOOK_KEY);
const writePins = (rec) => { try { ss()?.setItem(TAB_LOOK_KEY, JSON.stringify(rec)); } catch { /* blocked: the browser-wide look stands */ } };
const stored = (key) => ls()?.getItem(key) ?? null;

// At boot: a tab with a look of its own keeps it over a reload, unless the tabs are synced.
export const pinLook = () => {
  if (pins() && !lookSynced()) return;
  try { writePins(Object.fromEntries(LOOK_KEYS.map((key) => [key, stored(key)]))); } catch { /* storage blocked */ }
};

// Throws where storage is blocked, as localStorage does.
export const lookItem = (key) => {
  const own = lookSynced() ? null : pins();
  return own && key in own ? own[key] : stored(key);
};
// `value` null forgets it.
export const setLookItem = (key, value) => {
  const own = pins();
  if (own) writePins({ ...own, [key]: value });
  if (value === null) localStorage.removeItem(key); else localStorage.setItem(key, value);
};
// Takes the browser-wide value as this tab's own; false when it was that already.
export const adoptLookItem = (key) => {
  const own = pins(), next = stored(key);
  if (own && own[key] === next) return false;
  if (own) writePins({ ...own, [key]: next });
  return true;
};

export const sharedLook = () => readRecord(ls, SHARED_LOOK_KEY) ?? {};
// Tells the other tabs, only while synced.
export const shareLook = (patch) => {
  if (!lookSynced()) return;
  try { ls().setItem(SHARED_LOOK_KEY, JSON.stringify({ ...sharedLook(), ...patch })); } catch { /* storage full or blocked */ }
};
// A line colour carries the point colour, which a new one may have pinned (SettingsController.setColor).
export const shareDrawing = (app, ...fields) => {
  const shared = DRAWING_LOOK.filter((f) => fields.includes(f) || (f === 'pointColor' && fields.includes('color')));
  if (shared.length) shareLook(Object.fromEntries(shared.map((f) => [f, app[f]])));
};

const watchers = new Set();
// Heard when the switch moves and when another tab's look was worn.
export const onLookSync = (cb) => { watchers.add(cb); return () => watchers.delete(cb); };
export const announceLookSync = () => { for (const cb of watchers) cb(lookSynced()); };

// On, this tab's look becomes everyone's, the switch written last so a tab reading it finds the look whole.
// Off, each tab keeps what it wears.
export const storeLookSync = (on, shared = {}) => {
  try {
    if (on) {
      const own = pins() ?? {};
      for (const [key, value] of Object.entries(own)) if (value === null) ls().removeItem(key); else ls().setItem(key, value);
      ls().setItem(SHARED_LOOK_KEY, JSON.stringify(shared));
      ls().setItem(LOOK_SYNC_KEY, '1');
    } else {
      ls().removeItem(LOOK_SYNC_KEY);
      ls().removeItem(SHARED_LOOK_KEY);
    }
  } catch { /* storage blocked: every tab stays its own */ }
  announceLookSync();
};
