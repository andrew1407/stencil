// The voice visual on a listening mic, by motion mode: in the particle modes motes leave its tile and 24 spokes
// breathe with the level (spawn rate ∝ level², so room hum stays quiet); Neon throws splashes of light
// (voiceNeon.js), Sliding and Transition ring it with a rippling orb (voiceWave.js). One canvas per wearer, punched out under the tile
// so it passes behind the icon. Level is the `--voice-level` <html> variable (~60Hz); pure parts node-testable.
import { motionReduced, neonMotion, showDustAllowed } from '../motion/motionPrefs.js';
import { rgbOf } from '../motion/genie/neonLight.js';
import { themePalette, paletteTones } from './voicePalette.js';
import { edgePoint, rollCount } from './voiceEmit.js';
import { splashCount, newSplash, stepSplash, drawSplashes, SPLASH_MAX } from './voiceNeon.js';
import { createWave, stepWave, drawOrb } from './voiceWave.js';
import { mountCanvas, unmountCanvas, placeCanvas } from './voiceCanvas.js';

export const DUST_MARGIN = 56;            // canvas room around the tile, px
const DUST_MAX_LIVE = 540;         // motes alive at once, whatever the shouting
export const DUST_SILENCE = 0.06;         // below this level nothing is born
export const DUST_LIFE_MS = Object.freeze([420, 900]);   // a mote's life, min..max
export const DUST_RATE = 48;              // motes per frame at full level
export const DUST_TINTS = 6;              // palette stops, ink → accent
export const RING_SPOKES = 24;
export const RING_SPIN_MS = 8000;         // one revolution (the logo's logoRaysSpin clock)
export const RING_BEAT_MS = 1200;         // the shimmer beat (logoPulse's)
const RING_WIDTH = 1.2;            // hairline, px
// How far the spokes reach from the tile's centre: past its corners, further with the voice.
export const ringRadius = (w, h, level) => Math.hypot(w / 2, h / 2) + 8 + 14 * level;
// The ring's opacity at time t: 0.35 ↔ 0.6 on the beat.
export const ringAlpha = (t) => 0.35 + 0.25 * (0.5 - 0.5 * Math.cos((2 * Math.PI * t) / RING_BEAT_MS));
// Spoke angles at time t: evenly spaced, the whole set turning with RING_SPIN_MS.
export const ringAngles = (t) => {
  const a0 = ((t % RING_SPIN_MS) / RING_SPIN_MS) * 2 * Math.PI;
  return Array.from({ length: RING_SPOKES }, (_, i) => a0 + (i / RING_SPOKES) * 2 * Math.PI);
};

export const spawnCount = (level, dt, rnd) => rollCount(DUST_RATE, DUST_SILENCE, level, dt, rnd);

// A mote born on the edge of a w×h tile centred at (0,0): a uniformly random direction all the
// way round with a little angular jitter, so the corners fill as evenly as the sides.
export const newMote = (w, h, level, rnd = Math.random) => {
  const angle = rnd() * 2 * Math.PI;
  const { x, y } = edgePoint(w, h, angle);
  const speed = (22 + 90 * level) * (0.6 + 0.8 * rnd());   // px/s
  const dir = angle + (rnd() - 0.5) * 0.5;                  // ±0.25 rad of scatter
  return {
    x, y,
    vx: Math.cos(dir) * speed,
    vy: Math.sin(dir) * speed,
    age: 0,
    life: DUST_LIFE_MS[0] + rnd() * (DUST_LIFE_MS[1] - DUST_LIFE_MS[0]),
    size: 0.5 + rnd() * 1.2 + 0.5 * level,
    tint: Math.floor(rnd() * DUST_TINTS),   // which palette stop paints it
  };
};

// Advance a mote by dt ms: drift with drag, age; false once its life is spent.
export const stepMote = (m, dt) => {
  const k = dt / 1000;
  m.x += m.vx * k;
  m.y += m.vy * k;
  const drag = Math.exp(-dt / 500);
  m.vx *= drag;
  m.vy *= drag;
  m.age += dt;
  return m.age < m.life;
};

// Opacity over a life: quick in, long ease-out.
export const moteAlpha = (m) => {
  const p = m.age / m.life;
  return p < 0.1 ? p / 0.1 : 1 - (p - 0.1) / 0.9;
};

// Read with the palette once a second: getComputedStyle per frame forces a style pass.
const cornerRadius = (el) => parseFloat(getComputedStyle(el).borderTopLeftRadius) || 0;
const currentLevel = () => {
  const v = parseFloat(document.documentElement.style.getPropertyValue('--voice-level'));
  return Number.isFinite(v) ? Math.max(0, Math.min(1, v)) : 0;
};

// Which visual a listening mic wears: the particle modes' motes and ring, Neon's splashes of light, Sliding's and
// Transition's orb; none under reduced motion or None.
export const voiceVisualKind = () => {
  if (motionReduced()) return null;
  return showDustAllowed() ? 'dust' : neonMotion() ? 'neon' : 'wave';
};

// The ring: hairlines from the centre, fading at the tip; the tile punch-out clips them to start at its edge.
const paintRing = (ctx, cx, cy, R, tones, now) => {
  const g = ctx.createRadialGradient(cx, cy, R * 0.72, cx, cy, R);
  g.addColorStop(0, tones.light);
  g.addColorStop(1, tones.clear);
  ctx.strokeStyle = g;
  ctx.lineWidth = RING_WIDTH;
  ctx.lineCap = 'round';
  ctx.globalAlpha = ringAlpha(now);
  ctx.beginPath();
  for (const a of ringAngles(now)) {
    ctx.moveTo(cx, cy);
    ctx.lineTo(cx + Math.cos(a) * R, cy + Math.sin(a) * R);
  }
  ctx.stroke();
  ctx.globalAlpha = 1;
};
const paintMotes = (ctx, motes, cx, cy, palette) => {
  for (let i = 0, fill = null; i < motes.length; i++) {
    const m = motes[i], tint = palette[m.tint % palette.length];
    if (tint !== fill) ctx.fillStyle = fill = tint;
    ctx.globalAlpha = 0.9 * moteAlpha(m);
    ctx.beginPath();
    ctx.arc(cx + m.x, cy + m.y, m.size / 2, 0, Math.PI * 2);
    ctx.fill();
  }
  ctx.globalAlpha = 1;
};
// The tile's rounded rectangle is cleared out of the frame, so the visual passes under the icon while
// neighbouring controls stay under it.
const punchTile = (ctx, r, rad) => {
  ctx.globalCompositeOperation = 'destination-out';
  ctx.beginPath();
  if (ctx.roundRect) ctx.roundRect(DUST_MARGIN, DUST_MARGIN, r.width, r.height, rad);
  else ctx.rect(DUST_MARGIN, DUST_MARGIN, r.width, r.height);
  ctx.fill();
  ctx.globalCompositeOperation = 'source-over';
};

// Attach the emitter to a mic tile. `isOn` says whether the tile is listening (its
// own class); the loop starts when it turns on and winds down after it turns off.
export const attachVoiceDust = (el, isOn) => {
  if (!el || typeof document === 'undefined' || typeof requestAnimationFrame === 'undefined') return null;
  let canvas = null, ctx = null, frame = null, last = 0;
  let palette = null, tones = null, paletteAt = 0, rad = 0;
  const motes = [], splashes = [];
  let wave = createWave();
  const ensure = (behind) => {
    if (canvas && canvas.__behind === behind) return canvas;
    if (canvas) unmountCanvas(canvas, el);
    canvas = mountCanvas(el, behind);
    ctx = canvas.getContext('2d');
    return canvas;
  };
  const stop = () => {
    if (frame !== null) { cancelAnimationFrame(frame); frame = null; }
    motes.length = 0;
    splashes.length = 0;
    wave = createWave();
    if (canvas) { unmountCanvas(canvas, el); canvas = null; ctx = null; }
    last = 0;
  };
  const tick = (now) => {
    frame = null;
    const kind = isOn() ? voiceVisualKind() : null;
    if (!kind && !motes.length && !splashes.length) { stop(); return; }
    const dt = last ? Math.min(50, now - last) : 16.7;
    last = now;
    const r = el.getBoundingClientRect();
    const level = kind ? currentLevel() : 0;
    if (kind === 'dust') {
      const n = Math.min(spawnCount(level, dt), DUST_MAX_LIVE - motes.length);
      for (let i = 0; i < n; i++) motes.push(newMote(r.width, r.height, level));
    } else if (kind === 'neon') {
      const n = Math.min(splashCount(level, dt), SPLASH_MAX - splashes.length);
      for (let i = 0; i < n; i++) splashes.push(newSplash(r.width, r.height, level));
    } else if (kind === 'wave') stepWave(wave, level, dt);
    for (let i = motes.length - 1; i >= 0; i--) if (!stepMote(motes[i], dt)) motes.splice(i, 1);
    for (let i = splashes.length - 1; i >= 0; i--) if (!stepSplash(splashes[i], dt)) splashes.splice(i, 1);
    if (!palette || now - paletteAt > 1000) {
      [palette, paletteAt, rad] = [themePalette(DUST_TINTS), now, cornerRadius(el)];
      tones = paletteTones(palette);
    }
    const c = ensure(kind ? kind === 'wave' : !!canvas?.__behind);
    const dpr = window.devicePixelRatio || 1;
    const w = r.width + 2 * DUST_MARGIN, h = r.height + 2 * DUST_MARGIN;
    if (c.width !== Math.round(w * dpr) || c.height !== Math.round(h * dpr)) {
      c.width = Math.round(w * dpr); c.height = Math.round(h * dpr);
      c.style.width = `${w}px`; c.style.height = `${h}px`;
    }
    placeCanvas(c, r.left - DUST_MARGIN, r.top - DUST_MARGIN);
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.clearRect(0, 0, w, h);
    const cx = w / 2, cy = h / 2;
    if (kind === 'dust') paintRing(ctx, cx, cy, ringRadius(r.width, r.height, level), tones, now);
    paintMotes(ctx, motes, cx, cy, palette);
    if (splashes.length) drawSplashes(ctx, splashes, cx, cy, tones.accent);
    // A colour the palette could not read as rgb() (a skin's oklch) is painted onto a pixel instead, once.
    if (kind === 'wave') drawOrb(ctx, wave, cx, cy, Math.max(r.width, r.height) / 2 + 3, tones.rgb ??= rgbOf(tones.accent));
    punchTile(ctx, r, rad);
    frame = requestAnimationFrame(tick);
  };
  const start = () => { if (frame === null) frame = requestAnimationFrame(tick); };
  // The wearer's class flips when it starts/stops listening — that is the trigger.
  const mo = new MutationObserver(() => { if (isOn()) start(); });
  mo.observe(el, { attributes: true, attributeFilter: ['class'] });
  if (isOn()) start();
  return { start, stop, get live() { return motes.length + splashes.length; } };
};
