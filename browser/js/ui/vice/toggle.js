// The vice skin as a session (ui/skin/session.js runs it; ui/logo/stageTrigger.js dispatches here): the pink night
// on speckled grey, Neon motion and Neon line drawing, Pink on the dark face, the script mark and weapon-card glyphs,
// and its own map picture on the canvas with its word in pink, over a saved project too. The page's look is css/vice/'s.
import { createSkinSession } from '../skin/session.js';
import { swapGlyphs } from '../skin/glyphs.js';
import { VICE, SKIN_NAME, OFF_TOAST, IMAGE_NAME, PROJECT_NAME, wordLines } from './rules.js';
import { viceImageBlob } from './image.js';
import { setViceIcons } from './icons.js';
import { swapViceLogo, viceFavicon } from './logo.js';

export const viceSkin = createSkinSession({
  name: SKIN_NAME,
  look: VICE.look,
  tiles: true,
  offToast: OFF_TOAST,
  favicon: viceFavicon,
  scene: { imageName: IMAGE_NAME, projectName: PROJECT_NAME, image: VICE.image, wordLines,
    version: VICE.sceneVersion, blob: viceImageBlob },
  wear: (app, doc, { hex }) => {
    setViceIcons(true);
    swapGlyphs(doc.body, true);
    swapViceLogo(doc.body, true, hex);
  },
  repaint: (doc, { hex }) => swapViceLogo(doc.body, true, hex),
  shed: (app, doc) => {
    setViceIcons(false);
    swapGlyphs(doc.body, false);
    swapViceLogo(doc.body, false);
  },
});

export const viceActive = viceSkin.active;
export const toggleVice = viceSkin.toggle;
