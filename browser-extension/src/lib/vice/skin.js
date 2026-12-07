// The vice skin's live half, worn by lib/skin/install.js while <html data-skin="vice"> is stamped: every glyph a
// weapon card on the 32 grid, the script mark and favicon in the accent on screen. The pink night itself is
// lib/vice/*.css. Browser twins: js/ui/vice/toggle.js, icons.js, logo.js.
import { VICE_LOGO, hasViceIcon, viceFavicon, viceIconArt, viceLogoArt } from './rules.js';
import { skinOn } from '../skin/switch.js';
import { MARKS } from '../skin/page.js';
import { artSwap } from '../skin/artSwap.js';

export const isViceOn = (doc = globalThis.document) => skinOn(doc) === 'vice';

// The line-art's own paint, set aside so the card's fills and strokes are the only ones.
export const swapViceIcons = artSwap({
  attrs: ['viewBox', 'fill', 'stroke', 'stroke-width', 'stroke-linecap', 'stroke-linejoin', 'src'], flag: 'data-vc',
  has: hasViceIcon, iconArt: viceIconArt, logoArt: (accent) => viceLogoArt(VICE_LOGO.inner, accent),
  favicon: viceFavicon, grid: '0 0 32 32', clear: true,
});

export const makeViceSkin = (doc) => ({
  wear: (look) => swapViceIcons(doc.body, true, look.accent),
  tint: (look) => swapViceIcons(doc.body, true, look.accent, MARKS),
  shed: () => swapViceIcons(doc.body, false),
  dress: (node, look) => swapViceIcons(node, true, look.accent),
});
