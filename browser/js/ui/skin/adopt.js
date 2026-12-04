// A cheat code's look made the user's own settings: the skin's motion and accent are stored, so a
// relaunch keeps them until the user picks others. Off in the same session gives back what they
// replaced, unless the user moved it meanwhile. Desktop twin: ThemePainter::adoptSkinLook.
import { motionPrefs, setMotionPrefs } from '../motion/motionPrefs.js';

const sameMotion = (want) => {
  const now = motionPrefs();
  return Object.entries(want).every(([k, v]) => now[k] === v);
};
// Each switch the skin set and the user left alone, back to what it replaced.
const motionBack = (look, before) => {
  const now = motionPrefs();
  return Object.fromEntries(Object.keys(look).filter((k) => now[k] === look[k] && before[k] !== look[k]).map((k) => [k, before[k]]));
};

// `look`: { motion: Partial<MotionPrefs>, accent: preset key, theme?: 'light' | 'dark' }. Returns the give-back for off.
export const adoptLook = (app, look) => {
  const was = motionPrefs();
  const before = {
    motion: Object.fromEntries(Object.keys(look.motion).map((k) => [k, was[k]])),
    accent: app.accent, custom: app.customAccent || null, theme: app.accents?.themeMode ?? null,
  };
  if (!sameMotion(look.motion)) setMotionPrefs(look.motion);
  if (before.custom || before.accent !== look.accent) app.accents?.setAccent?.(look.accent);
  const themeSet = !!look.theme && app.theme !== look.theme;
  if (themeSet) app.accents?.setThemeMode?.(look.theme);
  // The accent goes back first, under the skin's still motion, so it repaints as desktop's does: no wipe, no dust.
  const giveBack = () => {
    const back = motionBack(look.motion, before.motion);
    const ownAccent = app.customAccent || app.accent !== look.accent;   // the user's own pick stands
    if (!ownAccent && before.custom) app.accents?.setCustomAccent?.(before.custom);
    else if (!ownAccent && before.accent !== look.accent) app.accents?.setAccent?.(before.accent);
    if (Object.keys(back).length) setMotionPrefs(back);
    if (themeSet && before.theme && app.accents?.themeMode === look.theme) app.accents.setThemeMode?.(before.theme);
  };
  // The motion mode the give-back will leave, read before it runs: an off floods in it.
  giveBack.landingMode = () => ({ ...motionPrefs(), ...motionBack(look.motion, before.motion) }).mode;
  return giveBack;
};
