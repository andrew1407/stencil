// The retrowave skin's live half, worn by lib/skin/install.js while <html data-skin="retrowave"> is stamped: every
// glyph a neon tube in its control's own colour, the night mark and favicon in the accent on screen, and the lamps
// flickering. The neon itself is lib/retrowave/*.css. Browser twins: js/ui/retrowave/toggle.js, icons.js, logo.js.
import { RETROWAVE_LOGO, hasRetrowaveIcon, retrowaveFavicon, retrowaveIconArt, retrowaveLogoArt } from './rules.js';
import { startLamps } from './lamps.js';
import { LAMP_PAGE } from './lampFrames.js';
import { skinOn } from '../skin/switch.js';
import { MARKS } from '../skin/page.js';
import { artSwap } from '../skin/artSwap.js';

export const isRetrowaveOn = (doc = globalThis.document) => skinOn(doc) === 'retrowave';

// An inline <svg> takes the tube (its viewBox, the 24 grid, stays) or the 64-grid mark; the crop page's <img> mark
// takes the favicon art as its source.
export const swapRetrowaveIcons = artSwap({
  attrs: ['viewBox', 'src'], flag: 'data-rw', has: hasRetrowaveIcon, iconArt: retrowaveIconArt,
  logoArt: (accent) => retrowaveLogoArt(RETROWAVE_LOGO.inner, accent), favicon: retrowaveFavicon,
});

export const makeRetrowaveSkin = (doc) => {
  let stopLamps = null;
  const leave = () => { stopLamps?.(); stopLamps = null; };
  return {
    enter: () => { leave(); stopLamps = startLamps(doc, LAMP_PAGE); },
    leave,
    wear: (look) => swapRetrowaveIcons(doc.body, true, look.accent),
    tint: (look) => swapRetrowaveIcons(doc.body, true, look.accent, MARKS),
    shed: () => swapRetrowaveIcons(doc.body, false),
    dress: (node, look) => swapRetrowaveIcons(node, true, look.accent),
    dispose: leave,
  };
};
