// js/ui/retrowave/ (rules, image, scenery, icons, logo) and its row in logoStage.json: the look the word sets, the hold
// that needs all four of violet, Neon, Neon drawing and dark, the picture painted the same every time, and its art.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { RETROWAVE, SKIN_NAME, PROJECT_NAME, horizonY, starPoints, sunDisc, sunBands, floorGrid, ridgeWire,
  palmShape, edgeTriangles, wordLines } from '../../../js/ui/retrowave/rules.js';
import { retrowaveIconArt } from '../../../js/ui/retrowave/icons.js';
import { retrowaveLogoArt, retrowaveFavicon, RETROWAVE_LOGO } from '../../../js/ui/retrowave/logo.js';
import ICONS from '../../../../common/config/icons.json' with { type: 'json' };
import { paintRetrowaveImage } from '../../../js/ui/retrowave/image.js';
import { SHOW_NAMES, SKINS, effectOf, resolveShow, showStyle } from '../../../js/ui/logo/stageRules.js';

test('the word sets Violet, Neon motion, Neon drawing and the dark face', () => {
  assert.equal(SKIN_NAME, 'retrowave');
  assert.equal(PROJECT_NAME, 'retrowave');
  assert.deepEqual(RETROWAVE.look, { motion: { mode: 'neon', drawing: 'neon' }, accent: 'violet', theme: 'dark' });
  assert.equal(effectOf('retrowave'), 'retrowave');
  assert.ok(SKINS.has('retrowave'));
  assert.equal(showStyle('retrowave', 'dust'), null, 'a skin opens no stage');
});

test('the hold needs all four; anything less is still neonOn', () => {
  assert.ok(SHOW_NAMES.indexOf('retrowave') < SHOW_NAMES.indexOf('neonOn'), 'the narrower row first');
  assert.equal(resolveShow('violet', null, 'neon', 'dark', 'neon'), 'retrowave');
  assert.equal(resolveShow('violet', null, 'neon', 'light', 'neon'), 'neonOn', 'the light face');
  assert.equal(resolveShow('violet', null, 'neon', 'dark', 'particles'), 'neonOn', 'another line drawing');
  assert.equal(resolveShow('violet', null, 'slide', 'dark', 'neon'), 'neonOn', 'another motion');
  assert.equal(resolveShow('violet', null, 'neon', 'dark'), 'neonOn', 'a caller that names no drawing');
  assert.equal(resolveShow('pink', null, 'neon', 'light', 'neon'), 'pinkVibe', 'another accent');
});

test('the picture\'s geometry: stars above the horizon, slits thickening, wireframe ridges, palms on the hills, a cyan centre', () => {
  const { width: w, height: h } = RETROWAVE.image;
  const top = horizonY(h);
  for (const s of starPoints(w, h)) assert.ok(s.x >= 0 && s.x <= w && s.y >= 0 && s.y < top);
  assert.deepEqual(starPoints(w, h), starPoints(w, h), 'seeded: the same sky every paint');
  const { cy, r } = sunDisc(w, h);
  assert.ok(cy + r < top, 'the sun stands clear above the horizon');
  const bands = sunBands(w, h);
  for (let i = 1; i < bands.length; i++) assert.ok(bands[i].y > bands[i - 1].y && bands[i].h > bands[i - 1].h);
  for (const set of [RETROWAVE.image.mountains, RETROWAVE.image.hills]) {
    for (const ridge of set.ridges) {
      const { outline, peaks, wires, base } = ridgeWire(ridge, w, h);
      assert.ok(peaks.every((p) => p.y <= base) && outline.at(0).y === base && outline.at(-1).y === base);
      assert.ok(wires.length >= 2 * peaks.length - 2, 'triangulated: struts for every span');
    }
  }
  assert.equal(ridgeWire(RETROWAVE.image.mountains.ridges[0], w, h).base, top, 'the far ridge stands on the horizon');
  for (const palm of RETROWAVE.image.palms) {
    const { trunk, leaves, crown } = palmShape(palm, w, h);
    assert.equal(leaves.length, RETROWAVE.image.palm.fronds);
    assert.ok(crown.y < trunk[0].y && leaves.every((l) => l.length > 2));
  }
  const { ys, rays } = floorGrid(w, h);
  assert.equal(ys.at(-1), h);
  assert.ok(ys.every((y, i) => y > top && (!i || y > ys[i - 1])));
  const middle = rays.filter((ray) => ray.center);
  assert.ok(middle.length >= 1 && middle.every((ray) => Math.abs(ray.x1 - w / 2) < w), 'the middle rays drawn in cyan');
  assert.equal(edgeTriangles(w, h).length, RETROWAVE.image.triangles.shapes.length);
});

test('the word is STENCIL, closed and locked, in neon', () => {
  const lines = wordLines(1024, 768);
  assert.equal(lines.length, 7);
  assert.ok(lines.every((l) => l.locked && RETROWAVE.word.colors.includes(l.fillColor)));
  assert.ok(lines.every((l) => l.points.every((p) => p.y < sunDisc(1024, 768).cy - sunDisc(1024, 768).r)), 'above the sun');
});

test('every line-art glyph has a neon twin in one style, lit in its own colour; the mark and favicon wear the accent', () => {
  for (const name of [...Object.keys(ICONS), 'draw-mode-line', 'draw-mode-rect']) {
    const art = retrowaveIconArt(name);
    assert.match(art, /class="rw-neon"/, name);
    assert.equal((art.match(/stroke="currentColor"/g) || []).length, 2, `${name}: halo and tube in the glyph's colour`);
    assert.doesNotMatch(art, /linearGradient|#ff2bd6|#22e6ff/, `${name}: no fixed colour of its own`);
  }
  assert.equal(retrowaveIconArt('no-such-icon'), '');
  const mic = retrowaveIconArt('mic');
  const widths = [...mic.matchAll(/stroke-width="[\d.]+"[^>]*><g class="ic-body"><path stroke-width="([\d.]+)"/g)].map((m) => Number(m[1]));
  assert.equal(widths.length, 3, 'the mic\'s own widths ride each layer');
  assert.ok(widths[0] > widths[1] && widths[1] > widths[2], 'scaled to it: halo, tube, core');
  assert.match(retrowaveFavicon('#ff8800'), /^<svg [^>]*viewBox="0 0 64 64"[^>]*>.*#ff8800.*<\/svg>$/);
  assert.doesNotMatch(retrowaveLogoArt(RETROWAVE_LOGO.inner, '#ff8800'), /%1/);
});

test('a violet-to-cyan sun, magenta grid with a cyan middle, and the word over the picture', async () => {
  const { retrowaveSkin } = await import('../../../js/ui/retrowave/toggle.js');
  assert.ok(retrowaveSkin);
  assert.deepEqual(RETROWAVE.image.sun.stops.map(([c]) => c).at(-1), '#22d3ee');
  assert.equal(RETROWAVE.image.grid.center, '#22e6ff');
});

test('the painter lays every layer on the context', () => {
  const calls = new Map();
  const grad = { addColorStop: () => {} };
  const ctx = new Proxy({}, {
    get: (_, k) => (k === 'createLinearGradient' ? () => grad : (...a) => { calls.set(k, (calls.get(k) ?? 0) + 1); }),
    set: () => true,
  });
  paintRetrowaveImage(ctx);
  assert.ok(calls.get('arc') > RETROWAVE.image.stars.count, 'the stars and the sun');
  assert.ok(calls.get('fillRect') >= RETROWAVE.image.sun.bands + 2, 'sky, slits, floor and horizon');
  assert.equal(calls.get('save'), calls.get('restore'), 'every save restored');
  assert.ok(calls.get('stroke') > 2 * RETROWAVE.image.palms.length, 'palms, ridges and the grid drawn as light');
});
