// A genie flight in the mode in force: under Neon, Sliding's flight painted as light (genie/neon.js);
// otherwise the warp itself (genie/flight.js). Browser twin: js/ui/motion/genie/play.js.
import { neonMotion } from '../../prefs/motionPrefs.js';
import { playGenie as playWarp, GENIE_OPEN_MS, GENIE_CLOSE_MS } from './flight.js';
import { neonLook, paintNeon, NEON_PAD_PX } from './neon.js';

export { GENIE_OPEN_MS, GENIE_CLOSE_MS };

// The accent is read once per flight: a swap mid-flight keeps the colour it started in.
export const neonPainter = () => {
  if (!neonMotion()) return null;
  const look = neonLook();
  return { pad: NEON_PAD_PX, paint: (ctx, shot, win, icon, side, p) => paintNeon(ctx, shot, win, icon, side, p, look) };
};

// A window's opening under Neon takes this much longer, so its beams and tracing frame read; its close keeps pace.
export const NEON_MODAL_OPEN_PACE = 1.3;
export const modalOpenMs = () => Math.round(GENIE_OPEN_MS * (neonMotion() ? NEON_MODAL_OPEN_PACE : 1));

export const playGenie = (shot, win, target, opts = {}) =>
  playWarp(shot, win, target, { ...opts, painter: opts.painter ?? neonPainter() });
