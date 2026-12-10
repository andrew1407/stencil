// The playstencil skin's live half, worn by lib/skin/install.js while <html data-skin="playstencil"> is stamped: the
// ground the accent lays the page on (--ps-ground, a pale one flagged data-ps-pale), the wave flowing in the sky
// (sky.js), every glyph bold white on the line-art's 24 grid and the tile mark and favicon in the ground. The look is
// lib/playstencil/*.css. Browser twins: js/ui/playstencil/toggle.js, icons.js, logo.js.
import { PLAYSTENCIL_LOGO, groundHex, isPale, playStencilFavicon, playStencilLogoArt } from './rules.js';
import { hasPlayStencilIcon, playStencilIconArt } from './icons.js';
import { setPlayStencilSky, retintPlayStencilSky } from './sky.js';
import { MARKS } from '../skin/page.js';
import { artSwap } from '../skin/artSwap.js';

export const GROUND_VAR = '--ps-ground';
export const PALE_ATTR = 'data-ps-pale';

const setGround = (doc, hex) => {
  const root = doc.documentElement, ground = hex === null ? null : groundHex(hex);
  if (ground) root.style?.setProperty?.(GROUND_VAR, ground); else root.style?.removeProperty?.(GROUND_VAR);
  if (ground && isPale(ground)) root.setAttribute(PALE_ATTR, ''); else root.removeAttribute(PALE_ATTR);
};

// The line-art's own paint, set aside so the gradient's fill and stroke are the only ones.
const swapPlayStencilIcons = artSwap({
  attrs: ['viewBox', 'fill', 'stroke', 'stroke-width', 'stroke-linecap', 'stroke-linejoin', 'src'], flag: 'data-ps',
  has: hasPlayStencilIcon, iconArt: playStencilIconArt, logoArt: (accent) => playStencilLogoArt(PLAYSTENCIL_LOGO.inner, accent),
  favicon: playStencilFavicon, grid: '0 0 24 24', clear: true,
});

export const makePlayStencilSkin = (doc) => ({
  wear: (look) => {
    setGround(doc, look.accent);
    swapPlayStencilIcons(doc.body, true, look.accent);
    setPlayStencilSky(doc, true);
  },
  tint: (look) => {
    setGround(doc, look.accent);
    swapPlayStencilIcons(doc.body, true, look.accent, MARKS);
    retintPlayStencilSky(doc);
  },
  shed: () => {
    setGround(doc, null);
    swapPlayStencilIcons(doc.body, false);
    setPlayStencilSky(doc, false);
  },
  dress: (node, look) => swapPlayStencilIcons(node, true, look.accent),
  dispose: () => setPlayStencilSky(doc, false),
});
