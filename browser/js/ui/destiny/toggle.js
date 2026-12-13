// The destiny skin as a session (ui/skin/session.js runs it; ui/logo/stageTrigger.js dispatches here): a skill tree of
// framed dark panels and lit slots over drifting smoke, Fire motion and Particles line drawing, Crimson on the dark
// face, the orb mark and silver emblems, and its own picture with its word in red. The look is css/destiny/'s.
import { createSkinSession } from '../skin/session.js';
import { swapGlyphs } from '../skin/glyphs.js';
import { DESTINY, SKIN_NAME, OFF_TOAST, IMAGE_NAME, PROJECT_NAME, wordLines } from './rules.js';
import { destinyImageBlob } from './image.js';
import { setDestinyIcons } from './icons.js';
import { swapDestinyLogo, destinyFavicon } from './logo.js';
import { repinDrawFaces } from '../panel/drawToggleUI.js';

export const destinySkin = createSkinSession({
  name: SKIN_NAME,
  look: DESTINY.look,
  tiles: true,
  offToast: OFF_TOAST,
  favicon: destinyFavicon,
  scene: { imageName: IMAGE_NAME, projectName: PROJECT_NAME, image: DESTINY.image, wordLines,
    version: DESTINY.sceneVersion, blob: destinyImageBlob },
  wear: (app, doc, { hex }) => {
    setDestinyIcons(true);
    swapGlyphs(doc.body, true);
    swapDestinyLogo(doc.body, true, hex);
    repinDrawFaces(app);
  },
  repaint: (doc, { hex }) => swapDestinyLogo(doc.body, true, hex),
  shed: (app, doc) => {
    setDestinyIcons(false);
    swapGlyphs(doc.body, false);
    swapDestinyLogo(doc.body, false);
    repinDrawFaces(app);
  },
});

export const destinyActive = destinySkin.active;
export const toggleDestiny = destinySkin.toggle;
