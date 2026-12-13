// js/ui/vice/ (rules, image, icons, logo) and its row in logoStage.json: the look the word sets, the hold that
// needs all four of pink, Neon, Neon drawing and dark, the shipped map, and its art.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { existsSync } from 'node:fs';
import { VICE, SKIN_NAME, PROJECT_NAME, wordLines } from '../../../js/ui/vice/rules.js';
import { viceIconArt, VICE_ICONS } from '../../../js/ui/vice/icons.js';
import { viceLogoArt, viceFavicon, VICE_LOGO } from '../../../js/ui/vice/logo.js';
import { MAP_URL, viceImageBlob, paintViceSea } from '../../../js/ui/vice/image.js';
import ICONS from '../../../../common/config/icons.json' with { type: 'json' };
import { SHOW_NAMES, SKINS, TYPED_WORDS, effectOf, resolveShow, showStyle } from '../../../js/ui/logo/stageRules.js';

test('the word is bewisenovice and sets Pink, Neon motion, Neon drawing and the dark face', () => {
  assert.equal(SKIN_NAME, 'vice');
  assert.equal(PROJECT_NAME, 'vice');
  assert.ok(TYPED_WORDS.includes('bewisenovice'));
  assert.deepEqual(VICE.look, { motion: { mode: 'neon', drawing: 'neon' }, accent: 'pink', theme: 'dark' });
  assert.equal(effectOf('beWiseNovice'), 'vice');
  assert.ok(SKINS.has('vice'));
  assert.equal(showStyle('beWiseNovice', 'dust'), null, 'a skin opens no stage');
});

test('the hold needs all four; anything less is still pinkVibe', () => {
  assert.ok(SHOW_NAMES.indexOf('beWiseNovice') < SHOW_NAMES.indexOf('pinkVibe'), 'the narrower row first');
  assert.equal(resolveShow('pink', null, 'neon', 'dark', 'neon'), 'beWiseNovice');
  assert.equal(resolveShow('pink', null, 'neon', 'light', 'neon'), 'pinkVibe', 'the light face');
  assert.equal(resolveShow('pink', null, 'neon', 'dark', 'particles'), 'pinkVibe', 'another line drawing');
  assert.equal(resolveShow('pink', null, 'slide', 'dark', 'neon'), 'pinkVibe', 'another motion');
  assert.equal(resolveShow('violet', null, 'neon', 'dark', 'neon'), 'retrowave', 'another accent');
});

test('the picture is the shipped map, or the plain sea where it cannot be fetched; the word lies on the open sea', async () => {
  const { width: w, height: h, src } = VICE.image;
  assert.ok(existsSync(new URL(`../../../../common/${src}`, import.meta.url)), 'the map ships in common/samples');
  assert.match(MAP_URL, /common\/samples\/vice\/map\.jpg$/);
  const map = new Blob(['jpeg']);
  assert.equal(await viceImageBlob(async (url) => ({ ok: url === MAP_URL, blob: async () => map })), map);
  // Unfetchable (refused or offline): the plain sea, painted at the map's size and encoded as a PNG.
  const drawn = [];
  const keep = globalThis.document;
  globalThis.document = { createElement: () => ({ getContext: () => ({ fillRect: (...a) => drawn.push(a) }),
    toBlob(done, type) { drawn.push([this.width, this.height, type]); done(new Blob(['png'], { type })); } }) };
  try {
    for (const fetcher of [async () => ({ ok: false }), async () => { throw new TypeError('Failed to fetch'); }]) {
      drawn.length = 0;
      const sea = await viceImageBlob(fetcher);
      assert.deepEqual([sea.type, drawn], ['image/png', [[0, 0, w, h], [w, h, 'image/png']]]);
    }
  } finally { globalThis.document = keep; }
  const painted = [];
  const sea = { fillRect: (...a) => painted.push(a) };
  paintViceSea(sea);
  assert.equal(sea.fillStyle, VICE.image.sea);
  assert.deepEqual(painted, [[0, 0, w, h]]);
  const lines = wordLines(w, h);
  assert.equal(lines.length, 7);
  for (const line of lines) assert.ok(line.locked && line.fillColor === '#ff8ad8' && line.points.every((p) => p.y < h * 0.12));
});

test('every glyph is weapon-card art: an own sheen, outlined pieces, no transform attribute; the mark is a pink script S', () => {
  const names = Object.keys(VICE_ICONS.icons);
  for (const name of [...Object.keys(ICONS), 'draw-mode-line', 'draw-mode-rect']) assert.ok(names.includes(name), `${name} has a card`);
  const ids = new Set();
  for (const name of names) {
    const art = viceIconArt(name);
    const id = art.match(/<linearGradient id="(vc\d+)"/)?.[1];
    assert.ok(id && !ids.has(id), `${name} mints a sheen of its own`);
    ids.add(id);
    const sheened = VICE_ICONS.icons[name].some((part) => part.s || part.t);
    if (sheened) assert.match(art, new RegExp(`url\\(#${id}\\)`), `${name} paints with it`);
    assert.match(art, new RegExp(`stroke="${VICE_ICONS.outline[0]}"`), `${name} is outlined`);
    assert.doesNotMatch(art, /transform="(?!translate)/, `${name}: hover.css moves the origin of a transform attribute`);
  }
  assert.match(viceIconArt('pencil'), /stop-color:var\(--vc-g1, /, 'the sheen a tile can re-tint');
  assert.equal(viceIconArt('no-such-icon'), '');
  assert.match(viceFavicon('#ff8800'), /^<svg [^>]*viewBox="0 0 64 64"[^>]*>.*#ff8800.*<\/svg>$/);
  assert.doesNotMatch(viceLogoArt(VICE_LOGO.inner, '#ff8800'), /%1/);
  assert.match(viceLogoArt(VICE_LOGO.inner, null), /#ec4899/, 'Pink without an accent');
});
