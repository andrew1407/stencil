// js/ui/playstencil/ (rules, wave, logo, icons) and its row in logoStage.json: the look the word sets, the hold that needs
// White or Blue under Transition motion, Transition drawing and the light face, the ground a pick lays, the ribbons.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { PLAYSTENCIL, WAVE, SKIN_NAME, PROJECT_NAME, groundHex, isPale, centreAt, spreadAt, strandAt, strandPoints, sparkleSeeds,
  sparkleAt, wordLines } from '../../../js/ui/playstencil/rules.js';
import { playStencilLogoArt, playStencilFavicon, PLAYSTENCIL_LOGO, PALE_INK } from '../../../js/ui/playstencil/logo.js';
import { playStencilIconArt, PLAYSTENCIL_SOLIDS } from '../../../js/ui/playstencil/icons.js';
import { SHOW_NAMES, SKINS, TYPED_WORDS, effectOf, resolveShow, showStyle } from '../../../js/ui/logo/stageRules.js';
import ICONS from '../../../../common/config/icons.json' with { type: 'json' };

test('the word is playstencil and sets Blue, Transition motion and drawing, and the light face', () => {
  assert.equal(SKIN_NAME, 'playstencil');
  assert.equal(PROJECT_NAME, 'PlayStencil');
  assert.equal(PLAYSTENCIL.strings.imageName, 'PlayStencil.png');
  assert.ok(TYPED_WORDS.includes('playstencil'));
  assert.deepEqual(PLAYSTENCIL.look, { motion: { mode: 'transition', drawing: 'transition' }, accent: 'blue',
    theme: 'light' });
  assert.equal(effectOf('playStencil'), 'playstencil');
  assert.ok(SKINS.has('playstencil'));
  assert.equal(showStyle('playStencil', 'dust'), null, 'a skin opens no stage');
});

test('the hold: White or Blue, Transition both ways, light; anything less is chase-me or nothing', () => {
  assert.ok(SHOW_NAMES.indexOf('playStencil') < SHOW_NAMES.indexOf('chaseMe'), 'the narrower row first');
  assert.equal(resolveShow('blue', '#FFFFFF', 'transition', 'light', 'transition'), 'playStencil');
  assert.equal(resolveShow('blue', null, 'transition', 'light', 'transition'), 'playStencil', 'Blue, the main colour');
  assert.equal(resolveShow('blue', '#ffffff', 'transition', 'dark', 'transition'), 'chaseMe', 'the dark face');
  assert.equal(resolveShow('blue', '#ffffff', 'slide', 'light', 'transition'), 'chaseMe', 'another motion');
  assert.equal(resolveShow('blue', '#ffffff', 'transition', 'light', 'neon'), 'chaseMe', 'another line drawing');
  assert.equal(resolveShow('blue', null, 'slide', 'light', 'transition'), 'someFruitCompany', 'sliding is aqua');
  assert.equal(resolveShow('blue', '#123456', 'transition', 'light', 'transition'), 'randomWalk', 'any other hex');
});

test('every pick grounds in its own colour; White and near-whites are pale, tints and greys are not', () => {
  assert.equal(groundHex('#FFFFFF'), '#ffffff');
  assert.equal(groundHex('#ef0000'), '#ef0000');
  assert.equal(groundHex(null), null, 'no hex: the page\'s accent');
  assert.equal(groundHex('blue'), null);
  for (const hex of ['#ffffff', '#f7f9fd', '#e6e8ec']) assert.equal(isPale(hex), true, hex);
  for (const hex of ['#64748b', '#000000', '#ffff80', '#2563eb', null]) assert.equal(isPale(hex), false, String(hex));
});

test('a ribbon: its strands stay inside its spread round the centre line, cross one another, and move with time', () => {
  const r = WAVE.ribbons[0];
  for (const u of [0, 0.2, 0.5, 0.9]) {
    for (const t of [0, 3.5, 40]) {
      const c = centreAt(r, u, t), s = spreadAt(r, u, t);
      assert.ok(s >= r.spreadShare[0] - 1e-9 && s <= r.spreadShare[1] + 1e-9);
      for (let i = 0; i < r.strands; i++) assert.ok(Math.abs(strandAt(r, i, u, t) - c) <= s + 1e-9);
    }
  }
  const order = (u) => Array.from({ length: r.strands }, (_, i) => strandAt(r, i, u, 0));
  const rank = (ys) => ys.map((y, i) => [y, i]).sort((a, b) => a[0] - b[0]).map(([, i]) => i).join();
  assert.notEqual(rank(order(0.1)), rank(order(0.6)), 'the strands cross');
  assert.notDeepEqual(strandPoints(r, 3, 0, 800, 600), strandPoints(r, 3, 5, 800, 600), 'it flows');
  const pts = strandPoints(r, 0, 0, 800, 600, 10);
  assert.equal(pts.length, 11);
  assert.deepEqual([pts[0][0], pts[10][0]], [0, 800]);
});

test('sparkles are seeded, ride the main ribbon and twinkle within their alpha', () => {
  const seeds = sparkleSeeds();
  assert.equal(seeds.length, WAVE.sparkles.count);
  assert.deepEqual(sparkleSeeds(), seeds);
  for (const t of [0, 7.3]) {
    for (const s of seeds) {
      const p = sparkleAt(s, t, 1000, 800);
      assert.ok(p.x >= 0 && p.x <= 1000);
      assert.ok(p.alpha >= 0 && p.alpha <= WAVE.sparkles.alpha[1] + 1e-9);
      const c = centreAt(WAVE.ribbons[0], p.x / 1000, t) * 800;
      assert.ok(Math.abs(p.y - c) <= WAVE.sparkles.spreadShare * 800 + 1);
    }
  }
});

test('the mark and favicon wash in the ground, inked grey when pale; the word is PLAY STENCIL in white', () => {
  const white = playStencilLogoArt(PLAYSTENCIL_LOGO.inner, '#ffffff'), red = playStencilLogoArt(PLAYSTENCIL_LOGO.inner, '#be123c');
  assert.match(white, /fill="#ffffff"/);
  assert.ok(white.includes(`stroke="${PALE_INK}"`) && !red.includes(PALE_INK), 'grey ink on a pale tile only');
  assert.match(red, /fill="#be123c"/);
  assert.ok(!/%[12]/.test(playStencilFavicon('#ffffff')));
  assert.match(playStencilFavicon('#ffffff'), /^<svg xmlns="http:\/\/www\.w3\.org\/2000\/svg" viewBox="0 0 64 64"/);
  const lines = wordLines(1024, 768);
  assert.equal(lines.length, 11, 'PLAY STENCIL: eleven letters, the space drawing nothing');
  assert.ok(lines.every((l) => l.locked && l.color === PLAYSTENCIL.word.stroke && l.points.length >= 3));
  assert.ok(lines.every((l) => l.points.every((p) => p.x >= 0 && p.x <= 1024 && p.y >= 0 && p.y <= 768)));
  const gapAfterY = lines[4].points[0].x - Math.max(...lines[3].points.map((p) => p.x));
  const gapInWord = lines[5].points[0].x - Math.max(...lines[4].points.map((p) => p.x));
  assert.ok(gapAfterY > gapInWord * 2, 'a word gap between PLAY and STENCIL');
});

test('every glyph has a face: the solid ones redrawn, the rest the line-art in a bold lit stroke', () => {
  for (const name of Object.keys(PLAYSTENCIL_SOLIDS)) assert.ok(name in ICONS, `${name} is a line-art name`);
  for (const name of Object.keys(ICONS)) {
    const art = playStencilIconArt(name);
    assert.match(art, /<linearGradient id="(ps\d+)"/);
    const id = /id="(ps\d+)"/.exec(art)[1];
    assert.ok(!art.includes('%g'));
    assert.match(art, PLAYSTENCIL_SOLIDS[name] ? new RegExp(`class="ps-solid" style="fill:url\\(#${id}\\)"`) : /class="ps-line"/);
  }
  assert.notEqual(/id="(ps\d+)"/.exec(playStencilIconArt('x'))[1], /id="(ps\d+)"/.exec(playStencilIconArt('x'))[1], 'one gradient each');
  assert.equal(playStencilIconArt('no-such-glyph'), '');
});
