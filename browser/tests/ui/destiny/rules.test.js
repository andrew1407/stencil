// js/ui/destiny/ (rules, image, icons, logo) and its row in logoStage.json: the look the word sets, the hold that
// needs green, Transition motion, Transition drawing and dark, the painted picture, and its art.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { DESTINY, SKIN_NAME, PROJECT_NAME, wordLines, burstEmbers, sigilTriangle, swirlEmbers } from '../../../js/ui/destiny/rules.js';
import { colorAt } from '../../../js/ui/skin/rules.js';
import { destinyIconArt, DESTINY_RUNES, DESTINY_RUNE_NAMES } from '../../../js/ui/destiny/icons.js';
import ICON_MOTION from '../../../../common/config/iconMotion.json' with { type: 'json' };
import { destinyLogoArt, destinyFavicon, DESTINY_LOGO } from '../../../js/ui/destiny/logo.js';
import { paintDestinyImage } from '../../../js/ui/destiny/image.js';
import ICONS from '../../../../common/config/icons.json' with { type: 'json' };
import { SHOW_NAMES, SKINS, TYPED_WORDS, effectOf, resolveShow, showStyle } from '../../../js/ui/logo/stageRules.js';

test('the word is lookofdestiny and sets Crimson, Fire motion, Particles drawing and the dark face', () => {
  assert.equal(SKIN_NAME, 'destiny');
  assert.equal(PROJECT_NAME, 'Look of Destiny');
  assert.ok(TYPED_WORDS.includes('lookofdestiny'));
  assert.deepEqual(DESTINY.look, { motion: { mode: 'fire', drawing: 'particles' }, accent: 'crimson', theme: 'dark' });
  assert.equal(effectOf('lookOfDestiny'), 'destiny');
  assert.ok(SKINS.has('destiny'));
  assert.equal(showStyle('lookOfDestiny', 'dust'), null, 'a skin opens no stage');
});

test('the hold needs all four; anything less is still the firework', () => {
  assert.ok(SHOW_NAMES.indexOf('lookOfDestiny') < SHOW_NAMES.indexOf('firework'), 'the narrower row first');
  assert.equal(resolveShow('crimson', null, 'fire', 'dark', 'particles'), 'lookOfDestiny');
  assert.equal(resolveShow('crimson', null, 'fire', 'light', 'particles'), 'firework', 'the light face');
  assert.equal(resolveShow('crimson', null, 'fire', 'dark', 'neon'), 'firework', 'another line drawing');
  assert.equal(resolveShow('maroon', null, 'fire', 'dark', 'particles'), 'firework', 'another red');
  assert.equal(resolveShow('crimson', null, 'water', 'dark', 'particles'), null, 'another motion');
});

test('the picture: a seeded burst of embers round the fire triangle, hot at its eye, more spiralling inside it', () => {
  const { width: w, height: h } = DESTINY.image;
  const burst = burstEmbers(w, h);
  assert.equal(burst.length, DESTINY.image.burst.count);
  assert.deepEqual(burstEmbers(w, h), burst, 'seeded: the same embers every paint');
  for (const e of burst) assert.ok(e.x >= 0 && e.x <= w && e.y >= 0 && e.y <= h && e.len > 0 && e.wid > 0 && e.alpha > 0);
  assert.match(burst[0].color, /^#[0-9a-f]{6}$/);
  const d = (e) => Math.hypot(e.x - w * DESTINY.image.burst.cxShare, e.y - h * DESTINY.image.burst.cyShare);
  const near = burst.filter((e) => d(e) < h * 0.2), far = burst.filter((e) => d(e) > h * 0.3);
  const mean = (xs, f) => xs.reduce((a, e) => a + f(e), 0) / xs.length;
  assert.ok(mean(near, (e) => e.len) > mean(far, (e) => e.len), 'bigger by the eye');
  assert.equal(colorAt([['#000000', 0], ['#ffffff', 1]], 0.5), '#808080');
  assert.equal(colorAt(DESTINY.image.burst.colors, 0), DESTINY.image.burst.colors[0][0]);
  const tri = sigilTriangle(w, h);
  assert.ok(tri.outer[0][1] < tri.inner[0][1], 'the band: the inner triangle inside the outer');
  assert.ok(tri.outer.every(([x, y]) => x > 0 && x < w && y > 0 && y < h));
  assert.equal(swirlEmbers(w, h).length, DESTINY.image.sigil.swirl.count);
  const calls = [];
  const ctx = new Proxy({}, {
    get: (o, k) => (k in o ? o[k] : (k.startsWith('create') ? () => ({ addColorStop: () => {} }) : (...a) => calls.push([k, a]))),
    set: (o, k, v) => { o[k] = v; return true; },
  });
  paintDestinyImage(ctx);
  assert.ok(calls.filter(([k]) => k === 'ellipse').length >= burst.length * 2, 'every ember is drawn, its glow under it');
  assert.ok(!calls.some(([k]) => k === 'quadraticCurveTo'), 'no strands, only embers');
  assert.ok(calls.some(([k]) => k === 'clip'), 'the swirl is held inside the triangle');
});

test('STENCIL across the top in the word\'s own colour with its rim, closed and locked', () => {
  const { width: w, height: h } = DESTINY.image;
  const lines = wordLines(w, h);
  assert.equal(lines.length, 7);
  for (const l of lines) {
    assert.equal(l.locked, true);
    assert.equal(l.fillColor, DESTINY.word.colors[0]);
    assert.equal(l.color, DESTINY.word.stroke);
    assert.ok(l.points.every((p) => p.y < h * 0.2));
  }
});

test('every glyph is a silver emblem: outlined in ink, filled with its own sheen, on the line-art grid', () => {
  assert.deepEqual(Object.keys(DESTINY_RUNES).sort(), [...DESTINY_RUNE_NAMES].sort(), 'the line-art names and the draw-mode faces, no more');
  for (const name of DESTINY_RUNE_NAMES) {
    const art = destinyIconArt(name);
    assert.match(art, /class="ds-rune"/, name);
    assert.match(art, /fill="url\(#ds\d+\)"/, `${name}: a silver body`);
    for (const n of art.matchAll(/-?\d+(?:\.\d+)?/g)) assert.ok(Number.isFinite(Number(n[0])), name);
    assert.doesNotMatch(art, /NaN|undefined/, name);
  }
  const a = destinyIconArt('pencil'), b = destinyIconArt('pencil');
  assert.notEqual(a.match(/id="(ds\d+)"/)[1], b.match(/id="(ds\d+)"/)[1], 'each copy mints its own sheen');
  assert.equal(destinyIconArt('no-such-glyph'), '');
});

test('each emblem keeps the hover hooks its line-art glyph moves, so the icon motion still plays', () => {
  const hooksOf = (markup) => new Set([...markup.matchAll(/class="(ic-[a-z-]+)"/g)].map((m) => m[1]));
  const moved = new Set(JSON.stringify(ICON_MOTION).match(/"hook":\s*"(ic-[a-z-]+)"/g).map((h) => h.match(/ic-[a-z-]+/)[0]));
  for (const [name, markup] of Object.entries(ICONS)) {
    const want = [...hooksOf(markup)].filter((h) => moved.has(h));
    const have = hooksOf(destinyIconArt(name));
    for (const h of want) assert.ok(have.has(h), `${name}: ${h}`);
  }
});

test('the mark takes the accent', () => {
  assert.match(destinyLogoArt(DESTINY_LOGO.inner, '#16a34a'), /stop-color="#16a34a"/);
  assert.doesNotMatch(destinyLogoArt(DESTINY_LOGO.inner, null), /%1/);
  assert.match(destinyFavicon('#047857'), /^<svg xmlns="http:\/\/www.w3.org\/2000\/svg" viewBox="0 0 64 64"/);
});
