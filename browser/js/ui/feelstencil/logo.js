// The header mark under the feelstencil skin (config/feelstencil.json `logo`): a silver orb with a gloss and the app's S
// of points in the tile colour (a light pick in the dark ink, or it melts into the silver), swapped in over the app's
// own art and put back when the skin goes; the favicon wears the same.
import { FEELSTENCIL, DEFAULT_TILE, tileHex } from './rules.js';
import { swapLogoArt } from '../skin/glyphs.js';
import { relativeLuminance, ON_ACCENT_DARK } from '../../core/settings/accents.js';

export const FEELSTENCIL_LOGO = FEELSTENCIL.logo;

// The orb's silver (#dcdfe2) and the WCAG contrast below which the S melts into it: white and pale yellow do, orange not.
const ORB_LUMINANCE = 0.73;
const MIN_MARK_CONTRAST = 1.6;
const markInk = (accent) => {
  const tile = tileHex(accent) ?? DEFAULT_TILE;
  return (ORB_LUMINANCE + 0.05) / (relativeLuminance(tile) + 0.05) < MIN_MARK_CONTRAST ? ON_ACCENT_DARK : tile;
};
export const feelStencilLogoArt = (art, accent) => art.replaceAll('%1', markInk(accent));

export const swapFeelStencilLogo = (root, on, accent = null) =>
  swapLogoArt(root, on, on ? (logo) => { logo.innerHTML = feelStencilLogoArt(FEELSTENCIL_LOGO.inner, accent); } : null);

export const feelStencilFavicon = (hex) =>
  `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">${feelStencilLogoArt(FEELSTENCIL_LOGO.inner, hex)}</svg>`;
