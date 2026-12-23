// Applies the saved theme, accent and motion mode to <html> BEFORE first paint. A CLASSIC
// <script> in index.html's <head> (modules defer → flash), so it cannot import
// core/settings/accents.js: the storage keys and light presets are inlined and kept in sync there.
// A look setting as core/settings/tabLook.js lookItem reads it: this tab's own over the browser's, unless the tabs are synced.
const savedLook = (key) => {
  let own = null;
  try { own = localStorage.getItem('drawingApp_syncLook') === '1' ? null : JSON.parse(sessionStorage.getItem('drawingApp_tabLook')); } catch { /* blocked */ }
  return own && key in own ? own[key] : localStorage.getItem(key);
};

(() => {
  const root = document.documentElement;

  let savedTheme = null;
  try {
    savedTheme = savedLook('drawingApp_theme');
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
    const accent = savedLook('drawingApp_accent');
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
    const saved = JSON.parse(savedLook('drawingApp_motion') || 'null');
    const mode = saved && typeof saved === 'object' ? String(saved.mode) : '';
    root.setAttribute('data-motion',
      ['particles', 'water', 'fire', 'neon', 'slide', 'transition', 'none'].includes(mode) ? mode : 'particles');
  } catch {
    root.setAttribute('data-motion', 'particles');   /* storage blocked or junk — the default */
  }
})();

(() => {
  const root = document.documentElement;
// The stored skin, stamped before first paint, or every control eased from the default face into it (user report: a
// white Blank image card). The lists mirror ui/logo/stageRules.js SKINS and the sessions' `still` and `tiles`.
  const SKIN_NAMES = ['webcore', 'aqua', 'retrowave', 'vice', 'destiny', 'creed', 'playstencil', 'feelstencil'];
  const STILL_SKINS = ['webcore', 'aqua'];
  const TILED_SKINS = ['retrowave', 'vice', 'destiny', 'creed', 'playstencil', 'feelstencil'];
// Each skin's sheets, css/<skin>/<name>.css in cascade order: config/skinSheets.json, the modules' table.
  const SKIN_SHEETS = {
    webcore: 'tokens chrome fields canvas tables windows menus notices chat icons',
    aqua: 'tokens chrome fields canvas menus windows notices',
    retrowave: 'tokens backdrop tiles glow windows',
    vice: 'tokens ground tiles windows chat glyphs',
    destiny: 'tokens ground tiles windows',
    creed: 'tokens ground tiles windows',
    playstencil: 'tokens ground tiles windows',
    feelstencil: 'tokens ground tiles windows',
  };
// A page that loads the skins (index.html's tag carries data-skin-sheets, after its own sheets) links the stored
// one's here, render-blocking, so the first paint wears it; ui/skin/load.js links the others on first wear.
  const linksSheets = !!document.currentScript?.hasAttribute('data-skin-sheets');
  try {
    const skin = savedLook('drawingApp_skin');
    if (SKIN_NAMES.includes(skin)) {
      root.setAttribute('data-skin', skin);
      root.setAttribute('data-skin-boot', '');
      if (STILL_SKINS.includes(skin)) root.setAttribute('data-skin-still', '');
      if (TILED_SKINS.includes(skin)) root.setAttribute('data-skin-tiles', '');
      if (linksSheets) {
        for (const name of SKIN_SHEETS[skin].split(' ')) {
          const link = document.createElement('link');
          link.rel = 'stylesheet';
          link.href = `css/${skin}/${name}.css`;
          link.setAttribute('blocking', 'render');
          document.head.append(link);
        }
      }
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
