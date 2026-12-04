// The vice skin's live half, worn by lib/skin/install.js while <html data-skin="vice"> is stamped: every glyph a
// weapon card on the 32 grid, the script mark and favicon in the accent on screen. The pink night itself is
// lib/vice/*.css. Browser twins: js/ui/vice/toggle.js, icons.js, logo.js.
import { VICE_LOGO, hasViceIcon, viceFavicon, viceIconArt, viceLogoArt } from './rules.js';
import { skinOn } from '../skin/switch.js';
import { GLYPHS, MARKS, glyphKeeper, glyphOf, glyphsAt } from '../skin/page.js';

export const isViceOn = (doc = globalThis.document) => skinOn(doc) === 'vice';

// The line-art's own paint, set aside so the card's fills and strokes are the only ones.
const KEPT_ATTRS = Object.freeze(['viewBox', 'fill', 'stroke', 'stroke-width', 'stroke-linecap', 'stroke-linejoin', 'src']);
const kept = glyphKeeper(KEPT_ATTRS, 'data-vc');

const wear = (el, name, accent) => {
  const isLogo = name === 'logo';
  if (kept.has(el) && !isLogo) return;
  kept.keep(el);
  if (el.tagName.toLowerCase() === 'img') {
    el.setAttribute('src', `data:image/svg+xml,${encodeURIComponent(viceFavicon(accent))}`);
  } else {
    for (const a of KEPT_ATTRS) el.removeAttribute(a);
    el.setAttribute('viewBox', isLogo ? '0 0 64 64' : '0 0 32 32');
    el.innerHTML = isLogo ? viceLogoArt(VICE_LOGO.inner, accent) : viceIconArt(name);
  }
  el.setAttribute('data-vc', '');
};

// The glyphs `selector` names at or under `root`, as weapon cards (`on`) or as they were.
export const swapViceIcons = (root, on, accent = null, selector = GLYPHS) => {
  for (const el of glyphsAt(root, selector)) {
    const name = glyphOf(el, hasViceIcon);
    if (!name) continue;
    if (on) wear(el, name, accent); else kept.restore(el);
  }
};

export const makeViceSkin = (doc) => ({
  wear: (look) => swapViceIcons(doc.body, true, look.accent),
  tint: (look) => swapViceIcons(doc.body, true, look.accent, MARKS),
  shed: () => swapViceIcons(doc.body, false),
  dress: (node, look) => swapViceIcons(node, true, look.accent),
});
