// js/ui/feelstencil/ (rules, logo, icons, image) and its row in logoStage.json: the look the word sets, the hold that
// needs Grass under Transition motion, Transition drawing and the light face, the tile colour, the picture.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { FEELSTENCIL, SKIN_NAME, PROJECT_NAME, DEFAULT_TILE, tileHex, tileInk, tileRects, wordLines } from '../../../js/ui/feelstencil/rules.js';
import { feelStencilLogoArt, feelStencilFavicon, FEELSTENCIL_LOGO } from '../../../js/ui/feelstencil/logo.js';
import { feelStencilIconArt, FEELSTENCIL_SOLIDS } from '../../../js/ui/feelstencil/icons.js';
import { SHOW_NAMES, SKINS, TYPED_WORDS, effectOf, resolveShow, showStyle } from '../../../js/ui/logo/stageRules.js';
import ACCENTS from '../../../../common/config/accents.json' with { type: 'json' };
import ICONS from '../../../../common/config/icons.json' with { type: 'json' };

test('the word is feelstencil and sets Grass, Transition motion and drawing, and the light face', () => {
  assert.equal(SKIN_NAME, 'feelstencil');
  assert.equal(PROJECT_NAME, 'FeelStencil');
  assert.ok(TYPED_WORDS.includes('feelstencil'));
  assert.deepEqual(FEELSTENCIL.look, { motion: { mode: 'transition', drawing: 'transition' }, accent: 'grass', theme: 'light' });
  assert.equal(effectOf('feelStencil'), 'feelstencil');
  assert.ok(SKINS.has('feelstencil'));
  assert.equal(showStyle('feelStencil', 'dust'), null, 'a skin opens no stage');
  assert.equal(DEFAULT_TILE, ACCENTS.find((a) => a.key === 'grass').hex, 'the fallback tile is Grass');
});

test('the hold: Grass alone, Transition both ways, light; anything less is make-it-small', () => {
  assert.ok(SHOW_NAMES.indexOf('feelStencil') < SHOW_NAMES.indexOf('makeItSmall'), 'the narrower row first');
  assert.equal(resolveShow('grass', null, 'transition', 'light', 'transition'), 'feelStencil');
  assert.equal(resolveShow('grass', null, 'transition', 'dark', 'transition'), 'makeItSmall', 'the dark face');
  assert.equal(resolveShow('grass', null, 'slide', 'light', 'transition'), 'makeItSmall', 'another motion');
  assert.equal(resolveShow('grass', null, 'transition', 'light', 'neon'), 'makeItSmall', 'another drawing');
  assert.equal(resolveShow('green', null, 'transition', 'light', 'transition'), 'makeItSmall', 'Green is the shrink show');
  assert.equal(resolveShow('blue', null, 'transition', 'light', 'transition'), 'playStencil', 'Blue stays playstencil');
});

test('every pick lays the tiles in its own colour; junk falls back to the page accent', () => {
  assert.equal(tileHex('#16A34A'), '#16a34a');
  assert.equal(tileHex(' #be123c '), '#be123c');
  assert.equal(tileHex(null), null);
  assert.equal(tileHex('grass'), null);
});

test('the mark is the orb with the S of points in the tile colour; the favicon wears it', () => {
  assert.match(feelStencilLogoArt(FEELSTENCIL_LOGO.inner, '#ff8800'), /stroke="#ff8800"/);
  assert.match(feelStencilLogoArt(FEELSTENCIL_LOGO.inner, 'junk'), new RegExp(`fill="${DEFAULT_TILE}"`));
  assert.doesNotMatch(feelStencilLogoArt(FEELSTENCIL_LOGO.inner, '#ff8800'), /%1/);
  for (const [hex, ink] of [['#16a34a', '#ffffff'], ['#000000', '#ffffff'], ['#ff8800', '#ffffff'], ['#ffffff', '#1a1a1a'],
    ['#facc15', '#1a1a1a'], ['junk', '#ffffff']]) assert.equal(tileInk(hex), ink, hex);
  for (const pale of ['#ffffff', '#ffff66']) assert.match(feelStencilLogoArt(FEELSTENCIL_LOGO.inner, pale), /stroke="#1a1a1a"/);
  assert.match(feelStencilLogoArt(FEELSTENCIL_LOGO.inner, '#000000'), /stroke="#000000"/);
  const fav = feelStencilFavicon('#16a34a');
  assert.match(fav, /^<svg xmlns="http:\/\/www\.w3\.org\/2000\/svg" viewBox="0 0 64 64"/);
  assert.match(fav, /url\(#flOrb\)/);
});

test('every line-art name has a face; the solid ones are flat white pictograms', () => {
  for (const name of Object.keys(ICONS)) assert.ok(feelStencilIconArt(name), name);
  for (const name of Object.keys(FEELSTENCIL_SOLIDS)) {
    assert.ok(ICONS[name], `${name} is a line-art name`);
    assert.match(feelStencilIconArt(name), /class="fl-solid" fill="currentColor"/);
  }
  assert.match(feelStencilIconArt('crop'), /class="fl-line"/);
  assert.equal(feelStencilIconArt('no-such-glyph'), '');
});

test('the picture: its tiles inside the image, one in focus; STENCIL over LIVE as closed locked lines in the panel', () => {
  const { width: w, height: h } = FEELSTENCIL.image;
  const tiles = tileRects(w, h);
  assert.equal(tiles.filter((t) => t.focus).length, 1);
  for (const t of tiles) assert.ok(t.x >= 0 && t.y >= 0 && t.x + t.w <= w && t.y + t.h <= h, JSON.stringify(t));
  const panel = tiles.find((t) => t.dark);
  const lines = wordLines(w, h);
  assert.equal(lines.length, 'STENCILLIVE'.length);
  for (const line of lines) {
    assert.equal(line.locked, true);
    assert.ok(line.points.length >= 4);
    for (const p of line.points) {
      assert.ok(p.x > panel.x && p.x < panel.x + panel.w && p.y > panel.y && p.y < panel.y + panel.h, JSON.stringify(p));
    }
  }
  const [stencilFoot, liveHead] = [Math.max(...lines[0].points.map((p) => p.y)), Math.min(...lines[7].points.map((p) => p.y))];
  assert.ok(stencilFoot < liveHead, 'LIVE sits under STENCIL');
  const orb = FEELSTENCIL.image.orb;
  assert.ok((orb.yShare + orb.rShare) * h < Math.min(...lines[0].points.map((p) => p.y)), 'the orb sits above the word');
});
