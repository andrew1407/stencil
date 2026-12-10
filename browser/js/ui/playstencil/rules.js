// The playstencil skin's table (config/playstencil.json) and the pure rules over it: the ground a pick lays the page on, the wave
// ribbons' strands and sparkles posed at a time in seconds on a w×h window, and the word's lines over the glyphs of
// webcore.json. A frame is a function of time alone, so nothing accumulates. DOM-free; the browser's alone.
import PLAYSTENCIL_DATA from '../../../../common/config/playstencil.json' with { type: 'json' };
import { WEBCORE } from '../webcore/rules.js';
import { round2, wordLinesOf } from '../skin/rules.js';
import { hash } from '../motion/genie/noise.js';

export const PLAYSTENCIL = PLAYSTENCIL_DATA;
export const SKIN_NAME = 'playstencil';
export const OFF_TOAST = PLAYSTENCIL.strings.off;
export const PROJECT_NAME = PLAYSTENCIL.strings.project;
export const IMAGE_NAME = PLAYSTENCIL.strings.imageName;
export const WAVE = PLAYSTENCIL.wave;

const TAU = 2 * Math.PI;
const lerp = (a, b, t) => a + (b - a) * t;
const noise = (i, salt) => hash(i + 1, salt);

const channels = (hex) => {
  const m = /^#([0-9a-f]{6})$/i.exec(String(hex ?? '').trim());
  return m ? [0, 2, 4].map((o) => parseInt(m[1].slice(o, o + 2), 16)) : null;
};

// The colour the page is grounded in: the accent's own, lower-cased; null for junk (the page's --accent then).
export const groundHex = (hex) => (channels(hex) ? String(hex).trim().toLowerCase() : null);

// White or a near-white: every channel at the floor or more, all close together. Its light face is silver-white.
export const isPale = (hex, spec = PLAYSTENCIL.pale) => {
  const ch = channels(hex);
  return !!ch && Math.min(...ch) >= spec.floor && Math.max(...ch) - Math.min(...ch) <= spec.spread;
};

// A ribbon's centre line at `u` (0–1 across the window) and `t` s, as a share of the height.
export const centreAt = (ribbon, u, t) => {
  let y = ribbon.yShare;
  for (const w of ribbon.waves) y += w.amp * Math.sin(TAU * (w.k * u + w.hz * t) + w.phase);
  return y;
};

// How far the ribbon's strands open at `u`, `t`: a share of the height between its spreadShare bounds.
export const spreadAt = (ribbon, u, t) => {
  const s = ribbon.spread, [lo, hi] = ribbon.spreadShare;
  return lerp(lo, hi, 0.5 + 0.5 * Math.sin(TAU * (s.k * u + s.hz * t) + s.phase));
};

// The turn every strand of the ribbon shares at `u`, `t` (rad), and how far strand `i` trails it.
export const turnAt = (ribbon, u, t) => TAU * (ribbon.twist.k * u + ribbon.twist.hz * t);
export const lagOf = (ribbon, i) => (Math.PI * ribbon.twist.turns * i) / Math.max(1, ribbon.strands - 1);

// Strand `i`'s height at `u`, `t` as a share: each strand turns round the centre a little behind the one before, so
// they cross and the ribbon seems to twist.
export const strandAt = (ribbon, i, u, t) =>
  centreAt(ribbon, u, t) + spreadAt(ribbon, u, t) * Math.sin(turnAt(ribbon, u, t) + lagOf(ribbon, i));

// One strand as `steps + 1` [x, y] px points across a w×h window.
export const strandPoints = (ribbon, i, t, w, h, steps = WAVE.steps) =>
  Array.from({ length: steps + 1 }, (_, n) => {
    const u = n / steps;
    return [round2(u * w), round2(strandAt(ribbon, i, u, t) * h)];
  });

// The sparkles' seeds: a place along the width, an offset round the main ribbon, a size, a twinkle rate and phase.
export const sparkleSeeds = (spec = WAVE.sparkles) => Array.from({ length: spec.count }, (_, i) => {
  const n = (k) => noise(i, spec.seed + k);
  return { u: n(0), dy: (n(1) - 0.5) * 2 * spec.spreadShare * n(2), r: lerp(spec.r[0], spec.r[1], n(3) ** 2),
    hz: lerp(spec.hz[0], spec.hz[1], n(4)), phase: TAU * n(5) };
});

// One sparkle at `t` s on a w×h window: sliding along the main ribbon and wrapping, twinkling in alpha.
export const sparkleAt = (s, t, w, h, spec = WAVE.sparkles, ribbon = WAVE.ribbons[0]) => {
  const u = (((s.u + spec.drift * t) % 1) + 1) % 1;
  const lit = 0.5 + 0.5 * Math.sin(TAU * s.hz * t + s.phase);
  const edge = Math.min(1, u / 0.08, (1 - u) / 0.08);
  return { x: round2(u * w), y: round2((centreAt(ribbon, u, t) + s.dy) * h), r: s.r,
    alpha: round2(lerp(spec.alpha[0], spec.alpha[1], lit * lit) * edge) };
};

// PLAY STENCIL as closed, locked, filled lines across the top of a w×h image, in white: webcore's glyphs and the
// word's own on the same grid; the space draws nothing.
const WORD = { ...WEBCORE.word, text: PLAYSTENCIL.word.text, glyphs: { ...WEBCORE.word.glyphs, ...PLAYSTENCIL.word.glyphs } };
export const wordLines = (w, h) => wordLinesOf(w, h, WORD, PLAYSTENCIL.word).filter((line) => line.points.length);
