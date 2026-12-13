// The playstencil skin as a session (ui/skin/session.js runs it; ui/logo/stageTrigger.js dispatches here): a console menu's
// ground washed in the accent's hue with a ribbon wave flowing across it, Transition motion and line drawing, Blue
// on the light face, bold white glyphs, the wave mark and its own picture with its word in white. The look
// is css/playstencil/'s; the accent's ground rides on <html> as --ps-ground, a pale one flagged data-ps-pale (rules.js).
import { createSkinSession } from '../skin/session.js';
import { swapGlyphs } from '../skin/glyphs.js';
import { PLAYSTENCIL, SKIN_NAME, OFF_TOAST, IMAGE_NAME, PROJECT_NAME, wordLines, groundHex, isPale } from './rules.js';
import { playStencilImageBlob } from './image.js';
import { setPlayStencilSky, retintPlayStencilSky } from './sky.js';
import { setPlayStencilIcons } from './icons.js';
import { swapPlayStencilLogo, playStencilFavicon } from './logo.js';
import { repinDrawFaces } from '../panel/drawToggleUI.js';

export const GROUND_VAR = '--ps-ground';
export const PALE_ATTR = 'data-ps-pale';
const setGround = (doc, hex) => {
  const root = doc.documentElement, ground = hex === null ? null : groundHex(hex);
  if (ground) root.style?.setProperty?.(GROUND_VAR, ground); else root.style?.removeProperty?.(GROUND_VAR);
  if (ground && isPale(ground)) root.setAttribute(PALE_ATTR, ''); else root.removeAttribute(PALE_ATTR);
};

export const playStencilSkin = createSkinSession({
  name: SKIN_NAME,
  look: PLAYSTENCIL.look,
  tiles: true,
  offToast: OFF_TOAST,
  favicon: playStencilFavicon,
  scene: { imageName: IMAGE_NAME, projectName: PROJECT_NAME, image: PLAYSTENCIL.image, wordLines,
    version: PLAYSTENCIL.sceneVersion, blob: playStencilImageBlob },
  wear: (app, doc, { hex }) => {
    setGround(doc, hex);
    setPlayStencilIcons(true);
    swapGlyphs(doc.body, true);
    setPlayStencilSky(doc, true);
    swapPlayStencilLogo(doc.body, true, hex);
    repinDrawFaces(app);
  },
  repaint: (doc, { hex }) => {
    setGround(doc, hex);
    swapPlayStencilLogo(doc.body, true, hex);
    retintPlayStencilSky(doc);
  },
  shed: (app, doc) => {
    setGround(doc, null);
    setPlayStencilIcons(false);
    swapGlyphs(doc.body, false);
    setPlayStencilSky(doc, false);
    swapPlayStencilLogo(doc.body, false);
    repinDrawFaces(app);
  },
  pause: (doc) => setPlayStencilSky(doc, false),
  resume: (doc) => setPlayStencilSky(doc, true),
});

export const playStencilActive = playStencilSkin.active;
export const togglePlayStencil = playStencilSkin.toggle;
