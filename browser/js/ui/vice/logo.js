// The header mark under the vice skin (config/vice.json `logo`): a handwritten pink S with a swash over a slanted
// speckled card on a black tile, swapped in over the app's own art and put back when the skin goes; the S and the
// rim wear the accent, as does the favicon.
import { VICE } from './rules.js';
import { swapLogoArt } from '../skin/glyphs.js';

export const VICE_LOGO = VICE.logo;

export const viceLogoArt = (art, accent) => art.replaceAll('%1', accent || '#ec4899');

export const swapViceLogo = (root, on, accent = null) =>
  swapLogoArt(root, on, on ? (logo) => { logo.innerHTML = viceLogoArt(VICE_LOGO.inner, accent); } : null);

export const viceFavicon = (hex) =>
  `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">${viceLogoArt(VICE_LOGO.inner, hex)}</svg>`;
