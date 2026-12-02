// The retrowave skin's live half, worn by lib/skin/install.js while <html data-skin="retrowave"> is stamped: every
// glyph a neon tube in its control's own colour, the night mark and favicon in the accent on screen, and the lamps
// flickering. The neon itself is lib/retrowave/*.css. Browser twins: js/ui/retrowave/toggle.js, icons.js, logo.js.
import { RETROWAVE_LOGO, hasRetrowaveIcon, retrowaveFavicon, retrowaveIconArt, retrowaveLogoArt } from './rules.js';
import { startLamps } from './lamps.js';
import { LAMP_PAGE } from './lampFrames.js';
import { skinOn } from '../skin/switch.js';
import { GLYPHS, MARKS, glyphKeeper, glyphOf, glyphsAt } from '../skin/page.js';

export const isRetrowaveOn = (doc = globalThis.document) => skinOn(doc) === 'retrowave';

const kept = glyphKeeper(['viewBox', 'src'], 'data-rw');

// An inline <svg> takes the tube (its viewBox, the 24 grid, stays) or the 64-grid mark; the crop page's <img> mark
// takes the favicon art as its source.
const wear = (el, name, accent) => {
  const isLogo = name === 'logo', isImg = el.tagName.toLowerCase() === 'img';
  if (kept.has(el) && !isLogo) return;
  kept.keep(el);
  if (isImg) el.setAttribute('src', `data:image/svg+xml,${encodeURIComponent(retrowaveFavicon(accent))}`);
  else if (isLogo) { el.setAttribute('viewBox', '0 0 64 64'); el.innerHTML = retrowaveLogoArt(RETROWAVE_LOGO.inner, accent); }
  else el.innerHTML = retrowaveIconArt(name);
  el.setAttribute('data-rw', '');
};

// The glyphs `selector` names at or under `root`, as neon (`on`) or as they were.
export const swapRetrowaveIcons = (root, on, accent = null, selector = GLYPHS) => {
  for (const el of glyphsAt(root, selector)) {
    const name = glyphOf(el, hasRetrowaveIcon);
    if (!name) continue;
    if (on) wear(el, name, accent); else kept.restore(el);
  }
};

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
