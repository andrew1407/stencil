// The feelstencil skin's pure rules: the tile colour a pick lays every button in and the ink that reads on it, and the
// orb mark and favicon with the S in that colour (feelstencil.json `logo`). feelstencil.json is a byte copy of
// common/config/ (tests/dataParity.test.js). Browser twins: js/ui/feelstencil/rules.js and logo.js
// (tests/portParityFunctions.test.js).
import FEELSTENCIL_DATA from './feelstencil.json' with { type: 'json' };
import { relativeLuminance, ON_ACCENT_DARK } from '../accent/ink.js';

export const FEELSTENCIL = FEELSTENCIL_DATA;
export const OFF_TOAST = FEELSTENCIL.strings.off;
export const DEFAULT_TILE = '#16a34a';

// The colour every tile is laid in: the accent's own, lower-cased; null for junk (the page's --accent then).
export const tileHex = (hex) => {
  const s = String(hex ?? '').trim();
  return /^#[0-9a-f]{6}$/i.test(s) ? s.toLowerCase() : null;
};

// The type and pictograms on a tile: white, the dashboard's own, until white falls under this WCAG contrast on it
// (white, pale yellow, lime), then the page's dark ink.
export const MIN_WHITE_CONTRAST = 2.2;
export const tileInk = (hex) => {
  const l = relativeLuminance(tileHex(hex) ?? DEFAULT_TILE);
  return 1.05 / (l + 0.05) < MIN_WHITE_CONTRAST ? ON_ACCENT_DARK : '#ffffff';
};

export const FEELSTENCIL_LOGO = FEELSTENCIL.logo;

// The orb's silver (#dcdfe2) and the WCAG contrast below which the S melts into it: white and pale yellow do, orange not.
const ORB_LUMINANCE = 0.73;
const MIN_MARK_CONTRAST = 1.6;
const markInk = (accent) => {
  const tile = tileHex(accent) ?? DEFAULT_TILE;
  return (ORB_LUMINANCE + 0.05) / (relativeLuminance(tile) + 0.05) < MIN_MARK_CONTRAST ? ON_ACCENT_DARK : tile;
};
export const feelStencilLogoArt = (art, accent) => art.replaceAll('%1', markInk(accent));

export const feelStencilFavicon = (hex) =>
  `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">${feelStencilLogoArt(FEELSTENCIL_LOGO.inner, hex)}</svg>`;
