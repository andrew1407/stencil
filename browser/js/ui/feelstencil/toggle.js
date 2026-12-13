// The feelstencil skin as a session (ui/skin/session.js runs it; ui/logo/stageTrigger.js dispatches here): a console
// dashboard's grey studio ground with its light breathing, flat square tiles in the accent's green, thin lower-case
// pivots, flat white pictograms, the orb mark and its own picture. Transition motion and line drawing, Grass on the light
// face. The look is css/feelstencil/'s; the accent's tile colour rides on <html> as --fl-tile (rules.js).
import { createSkinSession } from '../skin/session.js';
import { swapGlyphs } from '../skin/glyphs.js';
import { FEELSTENCIL, SKIN_NAME, OFF_TOAST, IMAGE_NAME, PROJECT_NAME, wordLines, tileHex, tileInk } from './rules.js';
import { feelStencilImageBlob } from './image.js';
import { setFeelStencilSky } from './sky.js';
import { setFeelStencilIcons } from './icons.js';
import { swapFeelStencilLogo, feelStencilFavicon } from './logo.js';
import { repinDrawFaces } from '../panel/drawToggleUI.js';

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

export const feelStencilSkin = createSkinSession({
  name: SKIN_NAME,
  look: FEELSTENCIL.look,
  tiles: true,
  offToast: OFF_TOAST,
  favicon: feelStencilFavicon,
  scene: { imageName: IMAGE_NAME, projectName: PROJECT_NAME, image: FEELSTENCIL.image, wordLines,
    version: FEELSTENCIL.sceneVersion, blob: feelStencilImageBlob },
  wear: (app, doc, { hex }) => {
    setTile(doc, hex);
    setFeelStencilIcons(true);
    swapGlyphs(doc.body, true);
    setFeelStencilSky(doc, true);
    swapFeelStencilLogo(doc.body, true, hex);
    repinDrawFaces(app);
  },
  repaint: (doc, { hex }) => {
    setTile(doc, hex);
    swapFeelStencilLogo(doc.body, true, hex);
  },
  shed: (app, doc) => {
    setTile(doc, null);
    setFeelStencilIcons(false);
    swapGlyphs(doc.body, false);
    setFeelStencilSky(doc, false);
    swapFeelStencilLogo(doc.body, false);
    repinDrawFaces(app);
  },
});

export const feelStencilActive = feelStencilSkin.active;
export const toggleFeelStencil = feelStencilSkin.toggle;
