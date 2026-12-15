// A skin's life over the page (ui/logo/stageTrigger.js dispatches here): the <html data-skin> stamp,
// the look its cheat code makes the user's own, the accent and theme watches that re-dress it, its
// favicon art and the scene an empty editor gets. Desktop twin: ThemePainter::toggleSkin.
import { accentHex, normalizeHex, setFaviconArt } from '../../core/settings/accents.js';
import { applyAccentFavicon, applyFaviconHex } from '../accent/favicon.js';
import { subscribe, EVENTS } from '../../eventBus/appBus.js';
import { watchShownAccent } from '../accent/shownAccent.js';
import { whileIdleHeld } from '../control/state.js';
import { settleSkinScene } from './scene.js';
import { storeSkin } from './stored.js';
import { enableSkinSheets } from './load.js';
import { adoptLook } from './adopt.js';
import { joinSwap, themeSwap, originOf } from '../motion/surface/themeSwapPlay.js';
import { MOTION_EVENT, motionReduced } from '../motion/motionPrefs.js';

export const SKIN_ATTR = 'data-skin';
// Stamped beside it by a skin whose interface stands still (css/skin/still.css); inert while the skin is lifted.
export const STILL_ATTR = 'data-skin-still';
// Stamped beside it by a skin dressed in the shared tile layer (css/skin/tiles.css); inert while the skin is lifted.
export const TILES_ATTR = 'data-skin-tiles';

// The skin lifted off the page under the CLI stage, which looks the same under every skin. Its moving ground
// (`pause` / `resume`, a skin's own) stops with it: hidden, it would still paint every frame.
let held = null;
const skins = new Map();
export const activeSkin = (doc = document) => held ?? doc.documentElement.getAttribute(SKIN_ATTR);
export const holdSkin = (doc) => {
  const root = doc?.documentElement;
  held = root?.getAttribute?.(SKIN_ATTR) ?? null;
  if (held) { root.removeAttribute(SKIN_ATTR); skins.get(held)?.pause?.(doc); }
  return held;
};
export const releaseSkin = (doc) => {
  const root = doc?.documentElement;
  if (held && root && !root.getAttribute(SKIN_ATTR)) { root.setAttribute(SKIN_ATTR, held); skins.get(held)?.resume?.(doc); }
  held = null;
};

// accentChanged carries the preset key, or the hex itself when the colour is a custom one.
const markHex = (v) => normalizeHex(v) || accentHex(v);
const currentHex = (app) => markHex(app.customAccent || app.accent);
const isDark = (doc) => doc.documentElement.getAttribute('data-theme') === 'dark';
// A skin put on or taken off by the user floods the page out of the header mark, its accent and theme riding that one
// flood. The view is re-measured in the same write, before the flood captures it (user report: the picture hung past the canvas).
const dressed = (app, doc, apply, flood, mode) => new Promise((done) => {
  const write = () => {
    try { apply(); app.zoomPan?.syncRoom(); } finally { done(); }
  };
  if (!flood) { write(); return; }
  themeSwap(write, () => originOf(doc.querySelector?.('.app-logo')), { mode });
});
const paintFavicon = (app) => {
  if (app.customAccent) applyFaviconHex(app.customAccent); else applyAccentFavicon(app.accent);
};

// Each skin's look by name, so a reset returns to the one on (ui/skin/defaults.js).
const looks = new Map();
export const activeLook = (doc = document) => looks.get(activeSkin(doc)) ?? null;

export const createSkinSession = (skin) => {
  looks.set(skin.name, skin.look);
  skins.set(skin.name, skin);
  let unwatch = [], giveBack = null;
  // The flood whose write (the stamp) has not run yet, and the toggles waiting behind it: under a flood the stamp is
  // written a frame later, and a second `on` that read it as off adopted the skin's own look as the user's.
  let stamping = null, queued = null;
  const dress = (app, doc, apply, flood, mode) => {
    let d = null, written = false;
    d = dressed(app, doc, () => { written = true; if (stamping === d) stamping = null; apply(); }, flood, mode);
    if (!written) stamping = d;
    return d;
  };
  const active = (doc = document) => activeSkin(doc) === skin.name;
  const shed = (app, doc, store) => {
    doc.documentElement.removeAttribute(SKIN_ATTR);
    for (const attr of [STILL_ATTR, TILES_ATTR]) doc.documentElement.removeAttribute(attr);
    if (held === skin.name) held = null;
    for (const stop of unwatch) stop();
    unwatch = [];
    setFaviconArt(null);
    skin.shed(app, doc); enableSkinSheets(skin.name, false, doc);
    if (store) giveBack?.();
    giveBack = null;
    paintFavicon(app);
    if (store) storeSkin(null);
  };
  // A flood plays the motion the page lands in: the skin's own going on, what its give-back leaves going off.
  const landing = () => skin.look?.motion?.mode ?? null;
  const off = async (app, doc, store, flood) => {
    await dress(app, doc, () => shed(app, doc, store), store && flood, (store && giveBack?.landingMode?.()) || null);
    return false;
  };
  const on = async (app, doc, openScene, entered, store, flood) => {
    let painted = null;
    const look = () => ({ hex: painted, dark: isDark(doc) });
    await dress(app, doc, () => {
      enableSkinSheets(skin.name, true, doc); doc.documentElement.setAttribute(SKIN_ATTR, skin.name);
      if (skin.still) doc.documentElement.setAttribute(STILL_ATTR, ''); else doc.documentElement.removeAttribute(STILL_ATTR);
      doc.documentElement.toggleAttribute(TILES_ATTR, !!skin.tiles);
      if (store) storeSkin(skin.name);
      giveBack = entered ? adoptLook(app, skin.look) : null;
      painted = currentHex(app);
      skin.wear(app, doc, look());
    }, entered && store && flood, landing());
    let still = motionReduced();
    unwatch = [
      // Motion turned off or back on: a ground that moves is repainted standing, or set moving again.
      subscribe(MOTION_EVENT, () => { if (motionReduced() !== still) { still = !still; skin.repaint(doc, look()); } }),
      // An accent is announced as its flood starts; the skin's ground is the flood's new look, painted with it.
      subscribe(EVENTS.accentChanged, (e) => { painted = markHex(e.detail); joinSwap(() => skin.repaint(doc, look())); }),
      subscribe(EVENTS.themeChanged, () => { (skin.onTheme ?? skin.repaint)(doc, look()); paintFavicon(app); }),
      // A row the accent menu previews re-dresses the skin and the tab's mark too, as it floods the default face.
      watchShownAccent(doc, (hex) => {
        if (hex === painted) return;
        painted = hex;
        skin.repaint(doc, look());
        applyFaviconHex(hex);
      }),
    ];
    setFaviconArt(skin.favicon);
    paintFavicon(app);
    if (openScene && !app.image) await whileIdleHeld(() => settleSkinScene(app, skin.scene), doc);
    return true;
  };
  // Resolves to the state left: `scene: false` opens no page, `entered: false` adopts no look (a relaunch),
  // `store: false` stores nothing, the look given back included (a tab following another's, whose writes count),
  // and `flood: false` dresses the page without a flood (the skin a switch takes off, under the new one's flood).
  const flip = (app, doc, { scene = true, entered = true, store = true, flood = true } = {}) =>
    (active(doc) ? off(app, doc, store, flood) : on(app, doc, scene, entered, store, flood));
  // A toggle asked while a stamp is pending runs after it, and after any toggle already waiting.
  const toggle = (app, doc = document, opts = {}) => {
    const wait = queued ?? stamping;
    if (!wait) return flip(app, doc, opts);
    const run = wait.then(() => flip(app, doc, opts));
    const mine = queued = run.then(() => {}, () => {}).then(() => { if (queued === mine) queued = null; });
    return run;
  };
  return { name: skin.name, offToast: skin.offToast, active, toggle, landing };
};
