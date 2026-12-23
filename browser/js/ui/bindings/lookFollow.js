// The tabs' looks kept one while "Sync visuals across tabs" is on: what another tab stored is worn here and written
// nowhere else. Off, a tab hears nothing but the switch itself. The preset accent rides the tabs' worker
// (core/launch/tabsCoordinator.js). Desktop twin: app/setup/WindowAssemblyState.cpp settingsChanged.
import { LOOK_SYNC_KEY, SHARED_LOOK_KEY, LOOK_KEYS, DRAWING_LOOK, lookSynced, lookItem, pinLook, adoptLookItem, sharedLook,
  storeLookSync, announceLookSync } from '../../core/settings/tabLook.js';
import { ACCENT_STORAGE_KEY } from '../../core/settings/accents.js';
import { FS_REVEAL_KEY, announceFsEdgeReveal } from '../../core/settings/fsReveal.js';
import { TOOLBAR_LAYOUT_KEY, announceToolbarLayout } from '../../core/settings/toolbarLayout.js';
import { TOOLBAR_ITEM_IDS } from '../toolbar/arrange.js';
import { THEME_STORAGE_KEY } from '../accent/controller.js';
import { SKIN_STORAGE_KEY } from '../skin/stored.js';
import { followStoredSkin } from '../logo/stageTrigger.js';
import { MOTION_STORAGE_KEY, adoptStoredMotionPrefs } from '../motion/motionPrefs.js';

const VISUAL_COLORS = Object.freeze({ defaultFillColor: 'fill', selGlowColor: 'selGlow', hoverRingColor: 'hoverRing', focusRingColor: 'focusRing' });
const LIVE = Object.freeze({ persist: false });

const wearDrawing = (app, field, value) => {
  if (field === 'holdDrawDelay') app.input.setHoldDrawDelay(value, LIVE);
  else if (field in VISUAL_COLORS) app.settings.setVisualColor(VISUAL_COLORS[field], value, LIVE);
  else app.settings.set(field, value, LIVE);
};

// The project's own layout is left to its next edit: the values are worn, never saved from here.
export const adoptSharedLook = (app, { flood = true } = {}) => {
  const { customAccent, ...drawing } = sharedLook();
  if (customAccent && customAccent !== app.customAccent) app.accents.setCustomAccent(customAccent, null, { flood, share: false });
  for (const field of DRAWING_LOOK) if (drawing[field] != null && drawing[field] !== app[field]) wearDrawing(app, field, drawing[field]);
};

const WEAR = Object.freeze({
  [THEME_STORAGE_KEY]: (app) => app.accents.setThemeMode(app.accents.themeMode),
  [MOTION_STORAGE_KEY]: () => adoptStoredMotionPrefs(),
  [SKIN_STORAGE_KEY]: (app) => followStoredSkin(app),
  [FS_REVEAL_KEY]: () => announceFsEdgeReveal(),
  [TOOLBAR_LAYOUT_KEY]: () => announceToolbarLayout(TOOLBAR_ITEM_IDS),
});
const adopt = (app, key) => { if (adoptLookItem(key)) WEAR[key]?.(app); };

const adoptAll = (app) => {
  for (const key of LOOK_KEYS) adopt(app, key);
  if (!sharedLook().customAccent) app.accents.followAccent(lookItem(ACCENT_STORAGE_KEY));
  adoptSharedLook(app);
};

// What each key another tab wrote means to this one while synced.
const HEARD = Object.freeze({
  [LOOK_SYNC_KEY]: adoptAll,
  [SHARED_LOOK_KEY]: (app) => adoptSharedLook(app),
  ...Object.fromEntries(Object.keys(WEAR).map((key) => [key, (app) => adopt(app, key)])),
});

export const setLookSync = (app, on) => {
  if (!!on === lookSynced()) return;
  storeLookSync(!!on, { customAccent: app.customAccent || null, ...Object.fromEntries(DRAWING_LOOK.map((f) => [f, app[f]])) });
};

export const followLook = (app) => {
  pinLook();
  if (lookSynced()) adoptSharedLook(app, { flood: false });
  window.addEventListener('storage', ({ key }) => {
    const isSynced = lookSynced();
    if (!HEARD[key] || (!isSynced && key !== LOOK_SYNC_KEY)) return;
    if (isSynced) HEARD[key](app);
    announceLookSync();
  });
  // A tab back from the bfcache heard nothing while it was away.
  window.addEventListener('pageshow', (e) => { if (e.persisted && lookSynced()) { adoptAll(app); announceLookSync(); } });
};
