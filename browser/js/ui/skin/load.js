// A session skin's module and stylesheets, fetched on its first wear rather than at boot. Its sheets
// (config/skinSheets.json) are linked after the app's own, the place index.html's cascade gives them;
// js/prePaintTheme.js links the stored skin's before first paint. Extension twin: lib/skin/install.js.
import SKIN_SHEETS from '../../config/skinSheets.json' with { type: 'json' };

export { SKIN_SHEETS };

// false in the single-file build, which folds every skin's sheets in (tools/singleFilePatterns.js).
const LAZY_SKIN_SHEETS = true;

const MODULES = Object.freeze({
  webcore: () => import('../webcore/toggle.js').then((m) => m.webcoreSkin),
  aqua: () => import('../aqua/toggle.js').then((m) => m.aquaSkin),
  retrowave: () => import('../retrowave/toggle.js').then((m) => m.retrowaveSkin),
  vice: () => import('../vice/toggle.js').then((m) => m.viceSkin),
  destiny: () => import('../destiny/toggle.js').then((m) => m.destinySkin),
  creed: () => import('../creed/toggle.js').then((m) => m.creedSkin),
  playstencil: () => import('../playstencil/toggle.js').then((m) => m.playStencilSkin),
  feelstencil: () => import('../feelstencil/toggle.js').then((m) => m.feelStencilSkin),
});
export const SKIN_NAMES = Object.freeze(Object.keys(MODULES));

// Resolves once every sheet has loaded or failed; a sheet already linked (by the pre-paint script or an
// earlier wear) is not linked twice. A document without a style engine (`sheet` absent) links nothing.
export const linkSkinSheets = (name, doc = globalThis.document) => {
  if (!LAZY_SKIN_SHEETS || !doc?.head) return Promise.resolve();
  const linked = new Set([...(doc.querySelectorAll?.('link[rel="stylesheet"]') ?? [])].map((l) => l.getAttribute('href')));
  const loads = [];
  for (const href of SKIN_SHEETS[name] ?? []) {
    if (linked.has(href)) continue;
    const link = doc.createElement('link');
    if (!('sheet' in link)) break;
    link.rel = 'stylesheet';
    link.href = href;
    loads.push(new Promise((done) => { link.onload = link.onerror = () => done(); }));
    doc.head.append(link);
  }
  return Promise.all(loads).then(() => {});
};

// A skin's sheets go on with it and off with it: one left on still costs every style pass of the page the
// matching of its rules, though they are scoped to a skin no longer worn. A sheet still loading stays on.
export const enableSkinSheets = (name, on, doc = globalThis.document) => {
  const hrefs = new Set(SKIN_SHEETS[name] ?? []);
  for (const link of doc?.querySelectorAll?.('link[rel="stylesheet"]') ?? []) {
    if (link.sheet && hrefs.has(link.getAttribute('href'))) link.sheet.disabled = !on;
  }
};

const sessions = new Map();
const pending = new Map();

// The session of a skin already fetched, or null.
export const loadedSkin = (name) => sessions.get(name) ?? null;
// Every session fetched so far: a skin worn now is among them.
export const loadedSkins = () => [...sessions.values()];

// The session, its sheets in place; one fetch per skin however often it is asked for.
export const loadSkin = (name, doc = globalThis.document) => {
  if (!MODULES[name]) return Promise.resolve(null);
  if (!pending.has(name)) {
    pending.set(name, Promise.all([MODULES[name](), linkSkinSheets(name, doc)]).then(([session]) => {
      sessions.set(name, session);
      return session;
    }, (err) => { pending.delete(name); throw err; }));
  }
  return pending.get(name);
};
