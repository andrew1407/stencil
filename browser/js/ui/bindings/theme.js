import { applyAccentFavicon } from '../accent/favicon.js';
import { wireThemeLens } from '../drag/themeLens.js';
import { THEME_STORAGE_KEY } from '../accent/controller.js';
import { SKIN_STORAGE_KEY } from '../skin/stored.js';
import { followStoredSkin } from '../logo/stageTrigger.js';
import { MOTION_STORAGE_KEY, adoptStoredMotionPrefs } from '../motion/motionPrefs.js';
export function wireTheme(app) {
  app.accents.updateThemeIcon();
  // Tint the tab favicon + status bar to the saved accent on load.
  applyAccentFavicon(app.accent);
  const toggle = document.getElementById('theme-toggle');
  toggle.addEventListener('click', (e) => {
    // Hand the wipe the button that was actually pressed — the fullscreen layer clones
    // this toolbar with duplicate ids, so looking it up by id can find a hidden copy.
    app.accents.setTheme(app.theme === 'dark' ? 'light' : 'dark', e.currentTarget);
  });
  wireThemeLens(toggle, app);
  window.matchMedia('(prefers-color-scheme: dark)').addEventListener('change', e => {
    if (app.accents.themeMode !== 'system') return;
    document.documentElement.setAttribute('data-theme', e.matches ? 'dark' : 'light');
    app.accents.updateThemeIcon();
  });
  // Another tab of this browser chose an appearance, a skin or its motion (a skin's look stores one): follow
  // it, as tabs follow its accent (tabsCoordinator). A pairing carries none: they are this browser's, not the project's.
  window.addEventListener('storage', (e) => {
    if (e.key === THEME_STORAGE_KEY) app.accents.setThemeMode(app.accents.themeMode);
    if (e.key === SKIN_STORAGE_KEY) followStoredSkin(app);
    if (e.key === MOTION_STORAGE_KEY) adoptStoredMotionPrefs();
  });
}
