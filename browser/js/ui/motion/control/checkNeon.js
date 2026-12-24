// Neon's check and uncheck (ui/control/swap.js): ticked, the box's rim is traced in neon from its left side and the
// tick is shot in as a laser line with a hot tip; unticked, the tick burns out with a flicker and the rim retracts.
// A small canvas over the box, in the accent. Desktop twin: support/control/swap/checkNeon.hpp.
import { motionMs } from '../motionPrefs.js';
import { neonLook } from '../genie/neon.js';
import { NEON_LIGHT_Z, smooth, stutter } from '../genie/neonLight.js';
import { arcOf, rimArms, traceArcs } from '../genie/neonRim.js';
import { canLight, lightOver, padded } from './revealNeon.js';

export const CHECK_NEON_MS = 380;
export const CHECK_NEON_CLASS = 'check-neon';
// On the box while its tick is on the way in: it stays empty until the light lands (animations/dust.css, user report).
export const CHECK_LIT_CLASS = 'check-lighting';
// Glow room around the box (px) and the rim's corner radius.
const PAD_PX = 12;
const RADIUS_PX = 3;
// The tick, in shares of the box: down into the elbow, then up to the right.
const TICK = [[0.22, 0.52], [0.42, 0.72], [0.8, 0.3]];

const GLOW = [[5, 0.14], [2.2, 0.4], [1, 0.95], [0.45, 1, [255, 255, 255]]];

// The lines one box's light runs along, built once for a play: the rim's two arms and the tick.
export const checkShape = (r) => ({
  arms: rimArms(r, RADIUS_PX), tick: arcOf(TICK.map(([u, v]) => [r.x + r.w * u, r.y + r.h * v])),
});

// One frame at `t` (0–1) of a check (`on`) or an uncheck, over the box `r` (canvas coordinates).
export function paintCheckNeon(ctx, r, on, t, look, { arms, tick } = checkShape(r)) {
  const color = look.colors[0];
  ctx.save();
  ctx.globalCompositeOperation = 'lighter';
  ctx.lineCap = 'round'; ctx.lineJoin = 'round';
  const fade = on ? 1 - smooth((t - 0.75) / 0.25) : 1 - smooth((t - 0.55) / 0.45);
  const traced = on ? smooth(t / 0.55) : 1 - smooth(t / 0.7);
  traceArcs(ctx, arms, traced, color, fade, GLOW, 1.6);
  const drawn = on ? smooth((t - 0.3) / 0.45) : 1;
  const flicker = on ? 1 : stutter(t, 24, 0.3, 0.35) * (1 - smooth((t - 0.1) / 0.5));
  if (drawn > 0) traceArcs(ctx, [tick], drawn, color, fade * flicker, GLOW, 2.2, on ? 6 : 0);
  ctx.restore();
}

// Plays over the box `el` in the page; false where nothing can paint (the state itself has already changed).
export function checkNeon(el, on, { ms = CHECK_NEON_MS } = {}) {
  try {
    if (!canLight(el)) return false;
    const b = el.getBoundingClientRect();
    if (!(b.width >= 6 && b.height >= 6)) return false;
    const box = { x: PAD_PX, y: PAD_PX, w: b.width, h: b.height }, shape = checkShape(box);
    const look = neonLook(document);
    const total = motionMs(ms);
    const played = lightOver(el, padded(b.left, b.top, b.left + b.width, b.top + b.height, PAD_PX), CHECK_NEON_CLASS, NEON_LIGHT_Z,
      total, (ctx, t) => paintCheckNeon(ctx, box, on, t, look, shape), () => el.classList?.remove(CHECK_LIT_CLASS));
    if (!played || !on) return played;
    el.style?.setProperty?.('--check-light-ms', `${total}ms`);
    el.classList?.add(CHECK_LIT_CLASS);   // after lightOver: the light it stops takes the class off as it goes
    return true;
  } catch { return false; }
}
