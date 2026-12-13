// The retrowave skin as a session (ui/skin/session.js runs it; ui/logo/stageTrigger.js dispatches here):
// the synthwave night, Neon motion and Neon line drawing, Violet on the dark face, the neon mark and glyphs,
// and its own picture on the canvas with its word in neon, over a saved project too. The page's neon is css/retrowave/'s.
import { createSkinSession } from '../skin/session.js';
import { swapGlyphs } from '../skin/glyphs.js';
import { RETROWAVE, SKIN_NAME, OFF_TOAST, IMAGE_NAME, PROJECT_NAME, wordLines } from './rules.js';
import { retrowaveImageBlob } from './image.js';
import { setRetrowaveIcons } from './icons.js';
import { swapRetrowaveLogo, retrowaveFavicon } from './logo.js';
import { startLamps } from './lamps.js';
import { LAMP_PAGE } from './lampFrames.js';

let stopLamps = null;

export const retrowaveSkin = createSkinSession({
  name: SKIN_NAME,
  look: RETROWAVE.look,
  tiles: true,
  offToast: OFF_TOAST,
  favicon: retrowaveFavicon,
  scene: { imageName: IMAGE_NAME, projectName: PROJECT_NAME, image: RETROWAVE.image, wordLines,
    version: RETROWAVE.sceneVersion, blob: retrowaveImageBlob },
  wear: (app, doc, { hex }) => {
    setRetrowaveIcons(true);
    swapGlyphs(doc.body, true);
    swapRetrowaveLogo(doc.body, true, hex);
    stopLamps?.();
    stopLamps = startLamps(doc, LAMP_PAGE);
  },
  repaint: (doc, { hex }) => swapRetrowaveLogo(doc.body, true, hex),
  shed: (app, doc) => {
    setRetrowaveIcons(false);
    swapGlyphs(doc.body, false);
    swapRetrowaveLogo(doc.body, false);
    stopLamps?.();
    stopLamps = null;
  },
});

export const retrowaveActive = retrowaveSkin.active;
export const toggleRetrowave = retrowaveSkin.toggle;
