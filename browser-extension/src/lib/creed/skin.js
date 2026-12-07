// The creed skin's live half, worn by lib/skin/install.js while <html data-skin="creed"> is stamped: the moving sky
// (sky.js) under the page, re-tinted with the accent, and the gold crest mark and favicon in the accent on screen;
// the glyphs keep their line-art, as in the browser. The glass and gold are lib/creed/*.css. Browser twins:
// js/ui/creed/toggle.js, logo.js.
import { CREED_LOGO, creedFavicon, creedLogoArt } from './rules.js';
import { setCreedSky, retintCreedSky } from './sky.js';
import { skinOn } from '../skin/switch.js';
import { MARKS } from '../skin/page.js';
import { artSwap } from '../skin/artSwap.js';

export const isCreedOn = (doc = globalThis.document) => skinOn(doc) === 'creed';

// The marks alone: an inline mark takes the 64-grid crest, the crop page's <img> mark the favicon art as its source.
const swapCrest = artSwap({
  attrs: ['viewBox', 'src'], flag: 'data-cr', has: () => false, iconArt: () => '',
  logoArt: (accent) => creedLogoArt(CREED_LOGO.inner, accent), favicon: creedFavicon,
});

// The marks at or under `root`, as the crest (`on`) or as they were.
export const swapCreedLogo = (root, on, accent = null) => swapCrest(root, on, accent, MARKS);

export const makeCreedSkin = (doc) => ({
  wear: (look) => { setCreedSky(doc, true); swapCreedLogo(doc.body, true, look.accent); },
  tint: (look) => { swapCreedLogo(doc.body, true, look.accent); retintCreedSky(doc); },
  shed: () => { setCreedSky(doc, false); swapCreedLogo(doc.body, false); },
  dress: (node, look) => swapCreedLogo(node, true, look.accent),
  dispose: () => setCreedSky(doc, false),
});
