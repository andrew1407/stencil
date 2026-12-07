// The header mark under the playstencil skin (config/playstencil.json `logo`): a tile washed in the page's ground with two wave
// strands and the app's S of points in white (grey on a pale ground), swapped in over the app's own art and put back
// when the skin goes; the favicon wears the same.
import { PLAYSTENCIL, groundHex, isPale } from './rules.js';
import { swapLogoArt } from '../skin/glyphs.js';

export const PLAYSTENCIL_LOGO = PLAYSTENCIL.logo;

// `%1` is the tile's wash, the ground the accent lays the page on; `%2` the ink, grey on a pale ground.
export const PALE_INK = '#3a3f48';
export const playStencilLogoArt = (art, accent) =>
  art.replaceAll('%1', groundHex(accent) ?? '#2563eb').replaceAll('%2', isPale(accent) ? PALE_INK : '#ffffff');

export const swapPlayStencilLogo = (root, on, accent = null) =>
  swapLogoArt(root, on, on ? (logo) => { logo.innerHTML = playStencilLogoArt(PLAYSTENCIL_LOGO.inner, accent); } : null);

export const playStencilFavicon = (hex) =>
  `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">${playStencilLogoArt(PLAYSTENCIL_LOGO.inner, hex)}</svg>`;
