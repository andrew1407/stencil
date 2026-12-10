// Applies the saved theme, accent and motion mode to <html> BEFORE first paint. A CLASSIC
// <script> in index.html's <head> (modules defer → flash), so it cannot import
// core/settings/accents.js: the storage keys and light presets are inlined and kept in sync there.
(() => {
  const root = document.documentElement;

  let savedTheme = null;
  try {
    savedTheme = localStorage.getItem('drawingApp_theme');
  } catch {
    /* storage blocked (private mode) — fall back to the system colour scheme below */
  }
  const prefersDark = window.matchMedia('(prefers-color-scheme: dark)').matches;
// 'system' resolves exactly as an unset value does (accentController THEME_MODES).
  const explicit = savedTheme === 'dark' || savedTheme === 'light';
  root.setAttribute('data-theme', explicit ? savedTheme : (prefersDark ? 'dark' : 'light'));

// An unknown accent leaves the :root default (css/theme.css). LIGHT_ACCENT_KEYS mirrors
// accents.js's derived list (the accent tests assert the two match).
  const LIGHT_ACCENT_KEYS = ['pink', 'orange', 'brown', 'yellow', 'grass', 'turquoise', 'aqua', 'sky', 'bluegray'];
  try {
    const accent = localStorage.getItem('drawingApp_accent');
    if (accent) {
      root.setAttribute('data-accent', accent);
// A light accent wants the dark on-accent ink from the first paint.
      if (LIGHT_ACCENT_KEYS.includes(accent)) root.setAttribute('data-accent-light', '');
    }
  } catch {
    /* storage blocked — keep the default accent */
  }

// The CSS half of ui/motion/motionPrefs.js: animations/motionModes.css keys off data-motion, which
// must be on <html> before the entrance plays. Keep in step with MOTION_STORAGE_KEY/MOTION_MODES.
  try {
    const saved = JSON.parse(localStorage.getItem('drawingApp_motion') || 'null');
    const mode = saved && typeof saved === 'object' ? String(saved.mode) : '';
    root.setAttribute('data-motion',
      ['particles', 'water', 'fire', 'neon', 'slide', 'transition', 'none'].includes(mode) ? mode : 'particles');
  } catch {
    root.setAttribute('data-motion', 'particles');   /* storage blocked or junk — the default */
  }

// The stored skin, stamped before first paint: stamped at boot, every control eased from the default face into it
// (user report: a white Blank image card). SKIN_NAMES and STILL_SKINS mirror ui/logo/stageRules.js SKINS and the still skins.
  const SKIN_NAMES = ['webcore', 'aqua', 'retrowave', 'vice', 'destiny', 'creed', 'playstencil', 'feelstencil'];
  const STILL_SKINS = ['webcore', 'aqua'];
  try {
    const skin = localStorage.getItem('drawingApp_skin');
    if (SKIN_NAMES.includes(skin)) {
      root.setAttribute('data-skin', skin);
      root.setAttribute('data-skin-boot', '');
      if (STILL_SKINS.includes(skin)) root.setAttribute('data-skin-still', '');
    }
  } catch {
    /* storage blocked — no skin */
  }

// In the extension's editor modal: the page itself loaded (no CSP or mixed-content refusal), told
// to the referrer's origin from <head>, before the module graph downloads.
  const hash = window.location?.hash || '';
  if (window.parent !== window && (hash.startsWith('#stencil=') || hash === '#stencil-await')) {
    try {
      const target = document.referrer ? new URL(document.referrer).origin : '*';
// The modal's payload never rides the frame's src, which the host page reads back through Resource
// Timing: the parent posts it once ready, and it lands in the fragment js/core/launch/controller.js reads.
      if (hash === '#stencil-await') window.addEventListener('message', function onHandoff(e) {
        const d = e.data;
        if (e.source !== window.parent || !d || d.source !== 'stencil-extension' || d.type !== 'handoff') return;
        if (typeof d.hash !== 'string' || !d.hash.startsWith('#stencil=')) return;
        window.removeEventListener('message', onHandoff);
        history.replaceState(null, '', location.pathname + location.search + d.hash);
        // Past index.js's wait the app booted empty: a reload boots it on the payload instead.
        if (document.documentElement.hasAttribute('data-handoff-late')) location.reload();
      });
      window.parent.postMessage({ source: 'stencil-modal', type: 'ready' }, target);
    } catch {
      /* ignore */
    }
  }
})();
