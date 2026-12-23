import { icon } from '../icons.js';
import { themeSwap, originOf, originOfId } from '../motion/surface/themeSwapPlay.js';
import { ACCENT_STORAGE_KEY, DEFAULT_ACCENT, isAccent, normalizeHex, accentHex, needsDarkGlyph } from '../../core/settings/accents.js';
import { lookItem, setLookItem, lookSynced, shareLook } from '../../core/settings/tabLook.js';
import { applyAccentFavicon, applyFaviconHex } from './favicon.js';
import { publish, EVENTS } from '../../eventBus/appBus.js';

// Three appearance modes, like the desktop and the extension; 'system' is the default.
// Same key as the pre-paint script (js/prePaintTheme.js), which resolves 'system' first.
export const THEME_STORAGE_KEY = 'drawingApp_theme';
export const THEME_MODES = Object.freeze(['system', 'light', 'dark']);

// 'system' is answered by the OS at call time, never stored resolved.
export const resolveThemeMode = (mode, prefersDark = typeof matchMedia === 'function'
  && matchMedia('(prefers-color-scheme: dark)').matches) =>
  (mode === 'dark' || mode === 'light') ? mode : (prefersDark ? 'dark' : 'light');

// Wipe origin: whichever of these toolbar icons is on screen; null ⇒ viewport centre.
// Sliding pours an accent change down from the top (motion/surface/themeSwapShape.js).
const ACCENT_POUR = { fromTop: true };
const themeOrigin = () => originOfId('theme-toggle') || originOfId('visuals-btn') || originOfId('settings-btn');
const accentOrigin = () => originOfId('visuals-btn') || originOfId('theme-toggle') || originOfId('settings-btn');

// ms between two paints of a dragged colour picker (dragCustomAccent).
const DRAG_PAINT_MS = 60;

// Theme/accent live on the document element (data-theme / data-accent / --accent);
// this controller does the writes, the app keeps the getters.
export class AccentController {
  #preview = null;
  #dragHex = null;
  #dragTimer = 0;
  constructor(app) {
    this.app = app;
  }

  setTheme(theme, originEl = null) {
    this.setThemeMode(String(theme).toLowerCase() === 'dark' ? 'dark' : 'light', originEl);
  }

// Same tri-state as the desktop (io/fileStore.hpp themeMode) and the extension
// (lib/prefs/shellTheme.js THEME_MODES). `originEl` is the control the wipe floods out of.
  setThemeMode(mode, originEl = null) {
    const next = THEME_MODES.includes(mode) ? mode : 'system';
// Only a palette change animates: two modes resolving to the same palette repaint nothing.
    const painted = document.documentElement.getAttribute('data-theme');
    if (resolveThemeMode(next) === painted) {
      setLookItem(THEME_STORAGE_KEY, next);
      this.updateThemeIcon();
      publish(EVENTS.themeChanged, next);
      return;
    }
    themeSwap(() => {
// 'system' is stored as itself and resolved for painting (controlsBinder follows the OS).
      document.documentElement.setAttribute('data-theme', resolveThemeMode(next));
      setLookItem(THEME_STORAGE_KEY, next);
      this.updateThemeIcon();
// The Appearance row in Default Visuals mirrors the toolbar's toggle.
      publish(EVENTS.themeChanged, next);
    }, () => originOf(originEl) || themeOrigin());
  }

  /** The stored appearance mode ('system' when unset or unreadable). */
  get themeMode() {
    try {
      const v = lookItem(THEME_STORAGE_KEY);
      return THEME_MODES.includes(v) ? v : 'system';
    } catch {
      return 'system';   // storage blocked (private mode) — the default stands
    }
  }

  updateThemeIcon() {
    const btn = document.querySelector('#theme-toggle');
    if (btn) btn.innerHTML = this.app.theme === 'dark' ? icon('sun') : icon('moon');
  }

// A light accent flags <html> so accent-backed controls take the dark ink (theme.css
// --on-accent); mirrors prePaintTheme.js.
  applyGlyphContrast(hex) {
    document.documentElement.toggleAttribute('data-accent-light', needsDarkGlyph(hex));
  }

  // `persist: false` paints a session accent (a skin's own): no store write, no other tab told.
  setAccent(key, originEl = null, { persist = true } = {}) {
    const next = this.applyAccent(key, originEl, { persist });
    if (persist && lookSynced()) { shareLook({ customAccent: null }); this.app.tabs.broadcastAccent(next); }
    this.announce(next);
  }

  // Another tab's accent, worn and told to no one; the one already on is not flooded again.
  followAccent(key) {
    if (!this.app.customAccent && this.app.accent === (isAccent(key) ? key : DEFAULT_ACCENT)) return;
    this.announce(this.applyAccent(key));
  }

// The new value rides in `detail`: themeSwap writes the attribute a beat later.
  announce(value) {
    publish(EVENTS.accentChanged, value);
  }

// Paint (and, unless told otherwise, persist) the accent in this tab; returns the resolved key.
  applyAccent(key, originEl = null, { persist = true } = {}) {
    const next = isAccent(key) ? key : DEFAULT_ACCENT;
    const el = document.documentElement;
    // A hover preview already painting this colour is committed in place, not flooded again.
    const shown = !!this.#preview && el.getAttribute('data-accent') === next && !el.style.getPropertyValue('--accent');
    this.#preview = null;
    const paint = () => {
      el.style.removeProperty('--accent'); // drop any custom (temp) override
      el.setAttribute('data-accent', next);
      if (persist) try { setLookItem(ACCENT_STORAGE_KEY, next); } catch { /* storage blocked — accent still applies this session, just won't persist */ }
      applyAccentFavicon(next);
      this.applyGlyphContrast(accentHex(next));
    };
    if (shown) paint();
    else themeSwap(paint, () => originOf(originEl) || accentOrigin(), ACCENT_POUR);
    return next;
  }

// Hover preview: the same flood, no persist/favicon/broadcast. The first call snapshots
// the committed accent; endAccentPreview() floods back to it.
  previewAccent(key, originEl = null) {
    if (!isAccent(key)) return;
    const el = document.documentElement;
    if (!this.#preview) this.#preview = { data: el.getAttribute('data-accent'),
                                          inline: el.style.getPropertyValue('--accent') };
    themeSwap(() => {
      el.style.removeProperty('--accent');
      el.setAttribute('data-accent', key);
      this.applyGlyphContrast(accentHex(key));
    }, () => originOf(originEl) || accentOrigin(), ACCENT_POUR);
  }

  endAccentPreview(originEl = null) {
    if (!this.#preview) return;
    const el = document.documentElement;
    const { data, inline } = this.#preview;
    this.#preview = null;
    themeSwap(() => {
      if (inline) el.style.setProperty('--accent', inline); else el.style.removeProperty('--accent');
      if (data) el.setAttribute('data-accent', data); else el.removeAttribute('data-accent');
      this.applyGlyphContrast(inline || accentHex(data || DEFAULT_ACCENT));
    }, () => originOf(originEl) || accentOrigin(), ACCENT_POUR);
  }

// This tab only, never stored, unless the tabs are synced (`share` false: taken from another). Returns '#rrggbb' or null when invalid. `flood` false paints in place: a
// colour picker's pick is already on screen under the pointer, so it never pours.
  setCustomAccent(hex, originEl = null, { flood = true, share = true } = {}) {
    const norm = normalizeHex(hex);
    if (!norm) return null;
    this.#preview = null;
    clearTimeout(this.#dragTimer);
    this.#dragTimer = 0;
    this.#dragHex = null;
    const paint = () => { this.#paint(norm); applyFaviconHex(norm); };
    if (flood) themeSwap(paint, () => originOf(originEl) || accentOrigin(), ACCENT_POUR);
    else paint();
    if (share) shareLook({ customAccent: norm });
    this.announce(norm);
    return norm;
  }

  #paint(hex) {
    document.documentElement.style.setProperty('--accent', hex);
    this.applyGlyphContrast(hex);
  }

  // A colour picker being dragged: its latest colour painted at most every DRAG_PAINT_MS, quietly — no flood, no
  // favicon, no notice — so the page never re-lights on every pixel the pointer moves. The picker's `change` commits.
  dragCustomAccent(hex) {
    const norm = normalizeHex(hex);
    if (!norm) return null;
    this.#dragHex = norm;
    this.#dragTimer ||= setTimeout(() => { this.#dragTimer = 0; this.#paint(this.#dragHex); }, DRAG_PAINT_MS);
    return norm;
  }

  // A drag that ended without its `change` (the picker dismissed, or back on its first colour): the accent the app
  // holds is painted again over whatever the drag left.
  endCustomAccentDrag() {
    if (!this.#dragHex) return;
    clearTimeout(this.#dragTimer);
    this.#dragTimer = 0;
    this.#dragHex = null;
    const el = document.documentElement;
    if (this.app.customAccent) { this.#paint(this.app.customAccent); return; }
    el.style.removeProperty('--accent');
    this.applyGlyphContrast(accentHex(el.getAttribute('data-accent') || this.app.accent || DEFAULT_ACCENT));
  }
}
