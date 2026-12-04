// The voice visuals Neon and Sliding wear (ui/dust/voiceNeon.js, voiceWave.js): splashes thrown with the level,
// an orb rippling with the level, and the mode each motion mode picks (voiceDust.js voiceVisualKind).
import test from 'node:test';
import assert from 'node:assert/strict';
import { splashCount, newSplash, stepSplash, splashAlpha, SPLASH_SILENCE } from '../../../js/ui/dust/voiceNeon.js';
import { edgePoint } from '../../../js/ui/dust/voiceEmit.js';
import { createWave, stepWave, orbRadius, drawOrb, ORB_POINTS, ORB_SWELL } from '../../../js/ui/dust/voiceWave.js';
import { voiceVisualKind } from '../../../js/ui/dust/voiceDust.js';
import { setMotionOverride } from '../../../js/ui/motion/motionPrefs.js';

test('Neon throws no splash in silence, more and longer ones the louder, each flying out and fading', () => {
  assert.equal(splashCount(SPLASH_SILENCE / 2, 16.7, () => 0), 0);
  assert.ok(splashCount(1, 16.7, () => 0.99) > splashCount(0.4, 16.7, () => 0.99));
  const quiet = newSplash(40, 32, 0.2, () => 0.5), loud = newSplash(40, 32, 1, () => 0.5);
  assert.ok(loud.len > quiet.len && loud.speed > quiet.speed);
  const s = newSplash(40, 32, 1, () => 0.25);
  const at = edgePoint(40, 32, s.a);
  assert.deepEqual([s.x, s.y], [at.x, at.y], 'born on the tile edge');
  const r0 = Math.hypot(s.x, s.y);
  assert.equal(stepSplash(s, 100), true);
  assert.ok(Math.hypot(s.x, s.y) > r0, 'it flies outward');
  const a = splashAlpha(s);
  while (stepSplash(s, 50));
  assert.ok(a > 0 && splashAlpha(s) <= 0.001, 'and fades out by the end of its life');
});

const ringOf = (wave, i, r0 = 30) => Array.from({ length: ORB_POINTS }, (_, k) => orbRadius(wave, i, (k / ORB_POINTS) * 2 * Math.PI, r0));

test('Sliding rings the mic with loops that rest round it in silence and swell with the voice', () => {
  const still = createWave();
  stepWave(still, 0, 16);
  assert.ok(ringOf(still, 0).every((r) => Math.abs(r - 30) <= 1.6), 'silence: a breathing ring at rest');
  const loud = createWave();
  for (let i = 0; i < 40; i++) stepWave(loud, 1, 16);
  assert.ok(loud.level > 0.95, 'the level eases up to the voice');
  const r = ringOf(loud, 0);
  assert.ok(Math.max(...r) - 30 > ORB_SWELL * 0.8 && Math.max(...r) - Math.min(...r) > 4, 'speech swells and ripples it');
  const once = createWave();
  stepWave(once, 1, 16);
  assert.ok(once.level < 0.5, 'one loud frame does not jump it');
  const b = ringOf(loud, 1);
  assert.ok(r.some((v, k) => Math.abs(v - b[k]) > 1), 'its loops ripple apart');
});

test('the orb traces three closed loops of ORB_POINTS vertices, each on its loop\'s radius, in the accent and its partner', () => {
  const calls = [], strokes = [];
  const ctx = new Proxy({}, {
    get: (t, k) => (k in t ? t[k] : (...a) => { calls.push([k, ...a]); return { addColorStop() {} }; }),
    set: (t, k, v) => { if (k === 'strokeStyle') strokes.push(v); t[k] = v; return true; },
  });
  const wave = createWave();
  for (let i = 0; i < 12; i++) stepWave(wave, 0.7, 16);
  const accent = [124, 58, 237];
  drawOrb(ctx, wave, 50, 40, 30, accent);
  const pts = calls.filter(([k]) => k === 'moveTo' || k === 'lineTo');
  assert.deepEqual(calls.filter(([k]) => k === 'moveTo' || k === 'closePath' || k === 'stroke').map(([k]) => k),
    ['moveTo', 'closePath', 'stroke', 'moveTo', 'closePath', 'stroke', 'moveTo', 'closePath', 'stroke']);
  assert.equal(pts.length, 3 * ORB_POINTS);
  for (const [i, k] of [[0, 0], [1, 17], [2, 71]]) {
    const a = (k / ORB_POINTS) * 2 * Math.PI, r = orbRadius(wave, i, a, 30);
    assert.deepEqual(pts[i * ORB_POINTS + k].slice(1), [50 + Math.cos(a) * r, 40 + Math.sin(a) * r]);
  }
  assert.equal(strokes[0], strokes[2], 'the outer loops wear the accent');
  assert.match(strokes[1], /^rgba\(79,189,251,/, 'the middle one its cool partner (a quarter accent, three of cyan)');
  drawOrb(ctx, wave, 50, 40, 30, [255, 0, 0]);
  assert.match(strokes[4], /^rgba\(112,174,191,/, 'another accent takes its own partner');
});

test('each motion mode picks its voice visual', () => {
  const kinds = {};
  for (const mode of ['particles', 'water', 'fire', 'neon', 'slide', 'transition', 'none']) {
    setMotionOverride({ mode });
    kinds[mode] = voiceVisualKind();
  }
  setMotionOverride(null);
  assert.deepEqual(kinds, { particles: 'dust', water: 'dust', fire: 'dust', neon: 'neon', slide: 'wave', transition: 'wave', none: null });
});
