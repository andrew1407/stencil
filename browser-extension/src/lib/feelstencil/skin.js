// The feelstencil skin's live half, worn by lib/skin/install.js while <html data-skin="feelstencil"> is stamped: the
// tile colour the accent lays every button in (--fl-tile) and the ink that reads on it, the studio's light in the sky
// (sky.js), every glyph a flat white pictogram on the line-art's 24 grid and the orb mark and favicon with the S in the
// tile colour. The look is lib/feelstencil/*.css. Browser twins: js/ui/feelstencil/toggle.js, icons.js, logo.js.
import { FEELSTENCIL_LOGO, feelStencilFavicon, feelStencilLogoArt, tileHex, tileInk } from './rules.js';
import { hasFeelStencilIcon, feelStencilIconArt } from './icons.js';
import { setFeelStencilSky } from './sky.js';
import { MARKS } from '../skin/page.js';
import { artSwap } from '../skin/artSwap.js';

export const TILE_VAR = '--fl-tile';
// The type and pictograms on a tile (rules.js tileInk) and their shadow, a light one under dark type.
export const ON_TILE_VAR = '--fl-on-tile';
export const ON_TILE_SHADOW_VAR = '--fl-on-tile-shadow';
const tileVars = (tile) => {
  const ink = tileInk(tile);
  const shadow = ink === '#ffffff' ? '0 1px 1px rgba(0, 0, 0, 0.3)' : '0 1px 0 rgba(255, 255, 255, 0.45)';
  return { [TILE_VAR]: tile, [ON_TILE_VAR]: ink, [ON_TILE_SHADOW_VAR]: shadow };
};
const setTile = (doc, hex) => {
  const style = doc.documentElement.style, tile = tileHex(hex);
  if (!tile) {
    for (const name of [TILE_VAR, ON_TILE_VAR, ON_TILE_SHADOW_VAR]) style?.removeProperty?.(name);
    return;
  }
  for (const [name, value] of Object.entries(tileVars(tile))) style?.setProperty?.(name, value);
};

// The line-art's own paint, set aside so the pictogram's fill and stroke are the only ones.
const swapFeelStencilIcons = artSwap({
  attrs: ['viewBox', 'fill', 'stroke', 'stroke-width', 'stroke-linecap', 'stroke-linejoin', 'src'], flag: 'data-fl',
  has: hasFeelStencilIcon, iconArt: feelStencilIconArt, logoArt: (accent) => feelStencilLogoArt(FEELSTENCIL_LOGO.inner, accent),
  favicon: feelStencilFavicon, grid: '0 0 24 24', clear: true,
});

export const makeFeelStencilSkin = (doc) => ({
  wear: (look) => {
    setTile(doc, look.accent);
    swapFeelStencilIcons(doc.body, true, look.accent);
    setFeelStencilSky(doc, true);
  },
  tint: (look) => {
    setTile(doc, look.accent);
    swapFeelStencilIcons(doc.body, true, look.accent, MARKS);
  },
  shed: () => {
    setTile(doc, null);
    swapFeelStencilIcons(doc.body, false);
    setFeelStencilSky(doc, false);
  },
  dress: (node, look) => swapFeelStencilIcons(node, true, look.accent),
  dispose: () => setFeelStencilSky(doc, false),
});
