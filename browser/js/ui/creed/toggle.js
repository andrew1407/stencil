// The creed skin as a session (ui/skin/session.js runs it; ui/logo/stageTrigger.js dispatches here): glass panels
// in thin gold over a misty sea of drifting motes, Water motion and Particles line drawing, Blue on the light face,
// the gold crest mark, and its own picture with its word in gold. The look is css/creed/'s.
import { createSkinSession } from '../skin/session.js';
import { CREED, SKIN_NAME, OFF_TOAST, IMAGE_NAME, PROJECT_NAME, wordLines } from './rules.js';
import { creedImageBlob } from './image.js';
import { setCreedSky, retintCreedSky } from './sky.js';
import { swapCreedLogo, creedFavicon } from './logo.js';
import { repinDrawFaces } from '../panel/drawToggleUI.js';

export const creedSkin = createSkinSession({
  name: SKIN_NAME,
  look: CREED.look,
  tiles: true,
  offToast: OFF_TOAST,
  favicon: creedFavicon,
  scene: { imageName: IMAGE_NAME, projectName: PROJECT_NAME, image: CREED.image, wordLines,
    version: CREED.sceneVersion, blob: creedImageBlob },
  wear: (app, doc, { hex }) => {
    setCreedSky(doc, true);
    swapCreedLogo(doc.body, true, hex);
    repinDrawFaces(app);
  },
  repaint: (doc, { hex }) => {
    swapCreedLogo(doc.body, true, hex);
    retintCreedSky(doc);
  },
  shed: (app, doc) => {
    setCreedSky(doc, false);
    swapCreedLogo(doc.body, false);
    repinDrawFaces(app);
  },
  pause: (doc) => setCreedSky(doc, false),
  resume: (doc) => setCreedSky(doc, true),
});

export const creedActive = creedSkin.active;
export const toggleCreed = creedSkin.toggle;
