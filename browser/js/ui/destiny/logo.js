// The header mark under the destiny skin (config/destiny.json `logo`): a silver diamond on a black tile holding a
// glowing orb and an angular ivory S rune, swapped in over the app's own art and put back when the skin goes; the
// orb and the inner diamond wear the accent, as does the favicon.
import { DESTINY } from './rules.js';
import { swapLogoArt } from '../skin/glyphs.js';

export const DESTINY_LOGO = DESTINY.logo;

export const destinyLogoArt = (art, accent) => art.replaceAll('%1', accent || '#be123c');

export const swapDestinyLogo = (root, on, accent = null) =>
  swapLogoArt(root, on, on ? (logo) => { logo.innerHTML = destinyLogoArt(DESTINY_LOGO.inner, accent); } : null);

export const destinyFavicon = (hex) =>
  `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">${destinyLogoArt(DESTINY_LOGO.inner, hex)}</svg>`;
