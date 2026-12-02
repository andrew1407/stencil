// The header mark under the retrowave skin (config/retrowave.json `logo`): a night panel with a slit sun over
// a grid floor and the brand's stroke as a cyan tube, swapped in over the app's own art and put back when the
// skin goes; its rim and floor wear the accent, as does the favicon.
import { RETROWAVE } from './rules.js';
import { swapLogoArt } from '../skin/glyphs.js';

export const RETROWAVE_LOGO = RETROWAVE.logo;

export const retrowaveLogoArt = (art, accent) => art.replaceAll('%1', accent || '#7c3aed');

export const swapRetrowaveLogo = (root, on, accent = null) =>
  swapLogoArt(root, on, on ? (logo) => { logo.innerHTML = retrowaveLogoArt(RETROWAVE_LOGO.inner, accent); } : null);

export const retrowaveFavicon = (hex) =>
  `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">${retrowaveLogoArt(RETROWAVE_LOGO.inner, hex)}</svg>`;
