import { applyAccentFavicon } from '../accent/favicon.js';
import { wireThemeLens } from '../drag/themeLens.js';
import { followLook } from './lookFollow.js';
export function wireTheme(app) {
  app.accents.updateThemeIcon();
  // Tint the tab favicon + status bar to the saved accent on load.
  applyAccentFavicon(app.accent);
  const toggle = document.getElementById('theme-toggle');
  toggle.addEventListener('click', (e) => {
    // The wipe blooms from the button that was pressed.
    app.accents.setTheme(app.theme === 'dark' ? 'light' : 'dark', e.currentTarget);
  });
  wireThemeLens(toggle, app);
  window.matchMedia('(prefers-color-scheme: dark)').addEventListener('change', e => {
    if (app.accents.themeMode !== 'system') return;
    document.documentElement.setAttribute('data-theme', e.matches ? 'dark' : 'light');
    app.accents.updateThemeIcon();
  });
  followLook(app);
}
