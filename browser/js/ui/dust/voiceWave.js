// Sliding's and Transition's voice visual: a glowing orb round the listening mic, three closed loops that ripple and swell with the
// voice, each turning its ripples at its own pace so they cross and part, drawn in the accent and a cool partner.
// The level is eased so the orb breathes rather than flickers. Pure parts node-testable; voiceDust.js runs the canvas.
import { rgba } from '../motion/genie/neonLight.js';
import { mixRgb } from './voicePalette.js';

const ORB_LOOPS = 3;
export const ORB_POINTS = 72;       // vertices per loop
export const ORB_SWELL = 9;         // px a loop reaches past its rest at full level: close round the tile
const ORB_EASE_MS = 90;             // the level's easing time constant
const PARTNER = [64, 232, 255];     // the cool hue the accent is paired with, as the reference orb's cyan

export const createWave = () => ({ level: 0, t: 0 });
export const stepWave = (wave, level, dt) => {
  wave.level += (Math.max(0, Math.min(1, level || 0)) - wave.level) * Math.min(1, dt / ORB_EASE_MS);
  wave.t += dt;
  return wave;
};

// Loop `i`'s radius at angle `a` (rad): its rest r0, a slow breath, and three sines (3, 5 and 2 lobes) turning
// at their own speeds, the whole ripple scaled by the eased level.
export const orbRadius = (wave, i, a, r0) => {
  const s = wave.t / 1000;
  const ripple = 0.5 * Math.sin(3 * a + s * (1.3 + 0.4 * i) + i * 2.1)
    + 0.3 * Math.sin(5 * a - s * (0.9 + 0.3 * i) + i)
    + 0.2 * Math.sin(2 * a + s * 0.7 + i * 4);
  return r0 + 1.5 * Math.sin(s * 2 + i) + wave.level * ORB_SWELL * (0.55 + 0.45 * ripple);
};

let partnerFor = null, partner = null;   // the last accent triple and its cool partner

// A faint core glow, then each loop stroked with a soft shadow, added together where they cross.
export const drawOrb = (ctx, wave, cx, cy, r0, accent) => {
  if (partnerFor !== accent) [partnerFor, partner] = [accent, mixRgb(accent, PARTNER, 0.75)];
  const R = r0 + ORB_SWELL;
  const core = ctx.createRadialGradient(cx, cy, r0 * 0.5, cx, cy, R);
  core.addColorStop(0, rgba(accent, 0.05 + 0.2 * wave.level));
  core.addColorStop(1, rgba(accent, 0));
  ctx.fillStyle = core;
  ctx.beginPath();
  ctx.arc(cx, cy, R, 0, 2 * Math.PI);
  ctx.fill();
  ctx.globalCompositeOperation = 'lighter';
  ctx.lineWidth = 1.6;
  ctx.lineJoin = 'round';
  ctx.shadowBlur = 8;
  for (let i = 0; i < ORB_LOOPS; i++) {
    const tint = i % 2 ? partner : accent;
    ctx.strokeStyle = ctx.shadowColor = rgba(tint, 0.55 + 0.4 * wave.level);
    ctx.beginPath();
    for (let k = 0; k < ORB_POINTS; k++) {
      const a = (k / ORB_POINTS) * 2 * Math.PI, r = orbRadius(wave, i, a, r0);
      if (k) ctx.lineTo(cx + Math.cos(a) * r, cy + Math.sin(a) * r);
      else ctx.moveTo(cx + Math.cos(a) * r, cy + Math.sin(a) * r);
    }
    ctx.closePath();
    ctx.stroke();
  }
  ctx.shadowBlur = 0;
  ctx.globalCompositeOperation = 'source-over';
};
