// Which look a drag wears under the Interface animation mode (motion/motionPrefs.js): motes of the mode's
// particle style on its targets' rims and in the ghost's wake, a neon rim, or a plain outline (Sliding,
// Transition, None and any reduced motion). Read when a target lights or a ghost lifts, so a mode change
// applies to the next drag. Desktop twin: desktop/src/support/drag/iconDrag.cpp.
import { motionReduced, particleStyle, neonMotion } from '../../motion/motionPrefs.js';

export const LOOK_OUTLINE = 'outline';
export const LOOK_MOTES = 'motes';
export const LOOK_NEON = 'neon';
export const LOOK_CLASS = Object.freeze({
  [LOOK_OUTLINE]: 'drop-look-outline', [LOOK_MOTES]: 'drop-look-motes', [LOOK_NEON]: 'drop-look-neon',
});
export const GHOST_NEON_CLASS = 'icon-drag-ghost-neon';

export const dragLook = () => {
  if (motionReduced()) return LOOK_OUTLINE;
  if (particleStyle()) return LOOK_MOTES;
  return neonMotion() ? LOOK_NEON : LOOK_OUTLINE;
};
