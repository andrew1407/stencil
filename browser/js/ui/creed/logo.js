// The header mark under the creed skin (config/creed.json `logo`): a gold-framed teal tile with a glowing gold crest,
// a blade-tipped S cradled by two curved blades over the horizon, swapped in over the app's own art and put back when
// the skin goes; the glow behind the crest wears the accent, as does the favicon.
import { CREED } from './rules.js';
import { swapLogoArt } from '../skin/glyphs.js';

export const CREED_LOGO = CREED.logo;

export const CREST_PATHS = CREED_LOGO.crest.map((d) => `<path d="${d}"/>`).join('');

// `%1` is the glow's accent, `%2` the crest's three shapes (drawn twice: a blurred glow, then the gold body).
export const creedLogoArt = (art, accent) => art.replaceAll('%1', accent || '#2563eb').replaceAll('%2', CREST_PATHS);

export const swapCreedLogo = (root, on, accent = null) =>
  swapLogoArt(root, on, on ? (logo) => { logo.innerHTML = creedLogoArt(CREED_LOGO.inner, accent); } : null);

export const creedFavicon = (hex) =>
  `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">${creedLogoArt(CREED_LOGO.inner, hex)}</svg>`;
