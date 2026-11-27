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
import { adoptLook } from './adopt.js';

export const SKIN_ATTR = 'data-skin';

// The skin lifted off the page under the CLI stage, which looks the same under every skin.
let held = null;
export const activeSkin = (doc = document) => held ?? doc.documentElement.getAttribute(SKIN_ATTR);
export const holdSkin = (doc) => {
  const root = doc?.documentElement;
  held = root?.getAttribute?.(SKIN_ATTR) ?? null;
  if (held) root.removeAttribute(SKIN_ATTR);
  return held;
};
export const releaseSkin = (doc) => {
  const root = doc?.documentElement;
  if (held && root && !root.getAttribute(SKIN_ATTR)) root.setAttribute(SKIN_ATTR, held);
  held = null;
};

// accentChanged carries the preset key, or the hex itself when the colour is a custom one.
const markHex = (v) => normalizeHex(v) || accentHex(v);
const currentHex = (app) => markHex(app.customAccent || app.accent);
const isDark = (doc) => doc.documentElement.getAttribute('data-theme') === 'dark';
const paintFavicon = (app) => {
  if (app.customAccent) applyFaviconHex(app.customAccent); else applyAccentFavicon(app.accent);
};

// Each skin's look by name, so a reset returns to the one on (ui/skin/defaults.js).
const looks = new Map();
export const activeLook = (doc = document) => looks.get(activeSkin(doc)) ?? null;

export const createSkinSession = (skin) => {
  looks.set(skin.name, skin.look);
  let unwatch = [], giveBack = null;
  const active = (doc = document) => activeSkin(doc) === skin.name;
  const off = (app, doc, store) => {
    doc.documentElement.removeAttribute(SKIN_ATTR);
    if (held === skin.name) held = null;
    for (const stop of unwatch) stop();
    unwatch = [];
    setFaviconArt(null);
    skin.shed(app, doc);
    if (store) giveBack?.();
    giveBack = null;
    paintFavicon(app);
    if (store) storeSkin(null);
    return false;
  };
  const on = async (app, doc, openScene, entered, store) => {
    doc.documentElement.setAttribute(SKIN_ATTR, skin.name);
    if (store) storeSkin(skin.name);
    giveBack = entered ? adoptLook(app, skin.look) : null;
    let painted = currentHex(app);
    const look = () => ({ hex: painted, dark: isDark(doc) });
    skin.wear(app, doc, look());
    unwatch = [
      subscribe(EVENTS.accentChanged, (e) => { painted = markHex(e.detail); skin.repaint(doc, look()); }),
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
  // Resolves to the state left: `scene: false` opens no page, `entered: false` adopts no look (a relaunch), and
  // `store: false` stores nothing, the look given back included (a tab following another's, whose writes count).
  const toggle = (app, doc = document, { scene = true, entered = true, store = true } = {}) =>
    (active(doc) ? Promise.resolve(off(app, doc, store)) : on(app, doc, scene, entered, store));
  return { name: skin.name, offToast: skin.offToast, active, toggle };
};
