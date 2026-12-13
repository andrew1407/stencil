// The session skins' live half: one watch over <html data-skin>, the face and the accent, dressing the
// page in the skin stamped (lib/prefs/shellPrefs.js), undressing the one that left, and dressing what
// is added meanwhile. Browser twin: js/ui/skin/session.js.
import { faviconSvg, pageApp, pageAccentHex, pageDark } from '../logo/accents.js';
import { setFavicon } from './page.js';
import { syncSkinActionIcon } from './actionIcon.js';
import { skinOn } from './switch.js';
import { motionReduced } from '../prefs/motionPrefs.js';

// Each skin's painter maker, fetched on its first wear (lib/skin/sheets.js asks before the stamp lands).
const MAKERS = Object.freeze({
  webcore: () => import('../webcore/skin.js').then((m) => m.makeWebcoreSkin),
  aqua: () => import('../aqua/skin.js').then((m) => m.makeAquaSkin),
  retrowave: () => import('../retrowave/skin.js').then((m) => m.makeRetrowaveSkin),
  vice: () => import('../vice/skin.js').then((m) => m.makeViceSkin),
  destiny: () => import('../destiny/skin.js').then((m) => m.makeDestinySkin),
  creed: () => import('../creed/skin.js').then((m) => m.makeCreedSkin),
  playstencil: () => import('../playstencil/skin.js').then((m) => m.makePlayStencilSkin),
  feelstencil: () => import('../feelstencil/skin.js').then((m) => m.makeFeelStencilSkin),
});
const made = new Map();     // name → the promise of its maker
const makers = new Map();   // name → its maker, once fetched
export const loadSkinPainters = (name) => {
  if (!Object.hasOwn(MAKERS, name)) return Promise.resolve(null);
  if (!made.has(name)) {
    made.set(name, MAKERS[name]().then((make) => { makers.set(name, make); return make; },
      (err) => { made.delete(name); throw err; }));
  }
  return made.get(name);
};
const installed = new WeakMap();   // document → dispose

// The look a skin paints in: the accent hex on screen, the face, and whether its sky may move.
const readLook = (root, app) => ({ accent: pageAccentHex(app), dark: pageDark(root), still: motionReduced() });
const keyOf = (name, look) => (name ? `${name}|${look.accent}|${look.dark}|${look.still}` : '');

// Watches `doc` for the session; a second install first disposes the first. Returns the disposer.
export const installSkins = (doc = document, win = globalThis) => {
  installed.get(doc)?.();
  const root = doc.documentElement;
  const app = pageApp();
  const skins = {};
  const skinOf = (name) => skins[name] ?? (makers.has(name) ? (skins[name] = makers.get(name)(doc, win)) : null);
  let painted = { key: '', name: null, dark: false, still: false };
  const paint = () => {
    const name = skinOn(doc);
    // A skin stamped before its painters came (the page's own stored one): painted once they are in.
    if (name && !skinOf(name)) {
      loadSkinPainters(name).then(() => { if (installed.get(doc) === dispose) paint(); }, () => {});
      return;
    }
    let look = readLook(root, app);
    if (keyOf(name, look) === painted.key) return;
    const prev = painted;
    if (prev.name && prev.name !== name) {
      skins[prev.name].shed();
      skins[prev.name].leave?.();
      look = readLook(root, app);
    }
    if (name && name !== prev.name) {
      skins[name].enter?.();
      look = readLook(root, app);
      skins[name].wear(look);
    } else if (name && (look.dark !== prev.dark || look.still !== prev.still)) skins[name].wear(look);   // a stilled sky stops its loop
    else if (name) skins[name].tint(look);
    painted = { key: keyOf(name, look), name, dark: look.dark, still: look.still };
    bodyWatch.takeRecords?.();   // the skin's own glyph writes are not additions to dress
    if (name || prev.name) {
      const mark = faviconSvg(look.accent);
      setFavicon(doc, mark);
      syncSkinActionIcon(doc, name ? mark : null);   // the toolbar wears the skin's mark too
    }
  };
  const sheets = win.StencilSkinSheets;
  if (sheets) sheets.prepare = loadSkinPainters;
  const rootWatch = new win.MutationObserver(paint);
  const bodyWatch = new win.MutationObserver((records) => {
    if (!painted.name) return;
    const look = readLook(root, app);
    for (const r of records) for (const n of r.addedNodes) if (n.nodeType === 1) skins[painted.name].dress(n, look);
  });
  rootWatch.observe(root, { attributes: true, attributeFilter: ['data-skin', 'data-theme', 'data-accent', 'data-motion', 'style'] });
  bodyWatch.observe(doc.body, { childList: true, subtree: true });
  paint();
  if (!skinOn(doc)) syncSkinActionIcon(doc, null);   // a skin left on no page: the toolbar's badge back
  const dispose = () => {
    rootWatch.disconnect();
    bodyWatch.disconnect();
    for (const skin of Object.values(skins)) skin.dispose?.();
    if (sheets?.prepare === loadSkinPainters) sheets.prepare = null;
    installed.delete(doc);
  };
  installed.set(doc, dispose);
  return dispose;
};
