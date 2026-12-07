// The destiny skin's live half, worn by lib/skin/install.js while <html data-skin="destiny"> is stamped: every
// glyph a silver emblem on the line-art's 24 grid (so its hover hooks keep their origins), the orb mark and favicon
// in the accent on screen. The smoky night itself is lib/destiny/*.css. Browser twins: js/ui/destiny/toggle.js,
// icons.js, logo.js.
import { DESTINY_LOGO, hasDestinyIcon, destinyFavicon, destinyIconArt, destinyLogoArt } from './rules.js';
import { skinOn } from '../skin/switch.js';
import { MARKS } from '../skin/page.js';
import { artSwap } from '../skin/artSwap.js';

export const isDestinyOn = (doc = globalThis.document) => skinOn(doc) === 'destiny';

// The line-art's own paint, set aside so the emblem's fills and strokes are the only ones.
export const swapDestinyIcons = artSwap({
  attrs: ['viewBox', 'fill', 'stroke', 'stroke-width', 'stroke-linecap', 'stroke-linejoin', 'src'], flag: 'data-ds',
  has: hasDestinyIcon, iconArt: destinyIconArt, logoArt: (accent) => destinyLogoArt(DESTINY_LOGO.inner, accent),
  favicon: destinyFavicon, grid: '0 0 24 24', clear: true,
});

export const makeDestinySkin = (doc) => ({
  wear: (look) => swapDestinyIcons(doc.body, true, look.accent),
  tint: (look) => swapDestinyIcons(doc.body, true, look.accent, MARKS),
  shed: () => swapDestinyIcons(doc.body, false),
  dress: (node, look) => swapDestinyIcons(node, true, look.accent),
});
