// js/ui/creed/ (rules, image, logo, motes) and its row in logoStage.json: the look the word sets, the hold that
// needs blue, Water motion, Particles drawing and the light face, the seamless mote sheets, the picture and the mark.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { CREED, SKIN_NAME, PROJECT_NAME, wordLines, sheetDiscs, sheetSvg, sheetUrl, wavePoints, seaMotes, hazeBlobs, bokehDiscs } from '../../../js/ui/creed/rules.js';
import { creedLogoArt, creedFavicon, CREED_LOGO, CREST_PATHS } from '../../../js/ui/creed/logo.js';
import { setCreedSky, SKY_CLASS } from '../../../js/ui/creed/sky.js';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { paintCreedImage } from '../../../js/ui/creed/image.js';
import { SHOW_NAMES, SKINS, TYPED_WORDS, effectOf, resolveShow, showStyle } from '../../../js/ui/logo/stageRules.js';

test('the word is stencilcreed and sets Aqua, Water motion, Particles drawing and the light face', () => {
  assert.equal(SKIN_NAME, 'creed');
  assert.equal(PROJECT_NAME, 'Stencil Creed');
  assert.ok(TYPED_WORDS.includes('stencilcreed'));
  assert.deepEqual(CREED.look, { motion: { mode: 'water', drawing: 'particles' }, accent: 'aqua', theme: 'light' });
  assert.equal(effectOf('stencilCreed'), 'creed');
  assert.ok(SKINS.has('creed'));
  assert.equal(showStyle('stencilCreed', 'dust'), null, 'a skin opens no stage');
});

test('the hold needs all four; anything less is still the water show or aqua', () => {
  assert.ok(SHOW_NAMES.indexOf('stencilCreed') < SHOW_NAMES.indexOf('waterShow'), 'the narrower row first');
  assert.equal(resolveShow('aqua', null, 'water', 'light', 'particles'), 'stencilCreed');
  assert.equal(resolveShow('aqua', null, 'water', 'dark', 'particles'), 'waterShow', 'the dark face');
  assert.equal(resolveShow('aqua', null, 'water', 'light', 'neon'), 'waterShow', 'another line drawing');
  assert.equal(resolveShow('blue', null, 'water', 'light', 'particles'), 'waterShow', 'another blue');
  assert.equal(resolveShow('blue', null, 'slide', 'light', 'particles'), 'someFruitCompany', 'sliding is aqua');
});

test('a mote sheet wraps: seeded, inside its tile, every disc near an edge repeated across it', () => {
  for (const spec of [CREED.motes.drift, { ...CREED.motes.drift, tile: 300, count: 400, blur: 0, seed: 3 }]) {
    const discs = sheetDiscs(spec);
    assert.deepEqual(sheetDiscs(spec), discs, 'seeded');
    assert.ok(discs.length >= spec.count);
    const reach = (d) => d.r + 3 * spec.blur;
    for (const d of discs) {
      assert.ok(d.x + reach(d) >= 0 && d.x - reach(d) <= spec.tile && d.r >= spec.r[0] && d.r <= spec.r[1]);
      const wraps = (v) => v - reach(d) < 0 || v + reach(d) > spec.tile;
      if (wraps(d.x)) {
        const twin = d.x < spec.tile / 2 ? d.x + spec.tile : d.x - spec.tile;
        assert.ok(discs.some((o) => Math.abs(o.x - twin) < 0.02 && o.y === d.y), 'its twin across the seam');
      }
    }
  }
  const svg = sheetSvg(CREED.motes.drift);
  assert.match(svg, /^<svg xmlns="http:\/\/www.w3.org\/2000\/svg" width="880" height="880">/);
  assert.match(svg, /feGaussianBlur stdDeviation="2.6"/);
  assert.match(sheetUrl(CREED.motes.drift), /^url\("data:image\/svg\+xml,%3Csvg/);
});

test('a wave line is whole wavelengths of a sine round its middle', () => {
  const pts = wavePoints(200, 50, 10, 0);
  assert.deepEqual(pts[0], [0, 50]);
  assert.equal(pts.at(-1)[0], 400);
  assert.ok(Math.abs(pts.at(-1)[1] - 50) < 0.01);
  assert.ok(pts.every(([, y]) => y >= 40 && y <= 60));
});

test('the sky goes in first under <body>, its sheets on it, once however often it is worn, and comes out again', () => {
  const body = createStubElement('body');
  const doc = installDom({ body });
  setCreedSky(doc, true);
  setCreedSky(doc, true);
  const skies = body.children.filter((c) => c.className === SKY_CLASS);
  assert.equal(skies.length, 1, 'a re-wear replaces the layer');
  const sky = skies[0];
  assert.equal(body.firstElementChild, sky);
  assert.equal(sky.getAttribute('aria-hidden'), 'true');
  assert.match(sky.style.getPropertyValue('--cr-drift-motes'), /^url\("data:image\/svg\+xml,/);
  assert.equal(sky.children.length, 5);
  assert.equal(sky.children[0].className, 'cr-sky-sea', 'the sea canvas lies at the back');
  setCreedSky(doc, false);
  assert.equal(body.children.length, 0);
  setCreedSky(null, true);
});

test('the picture: a sea of motes shrinking and brightening to the horizon, haze and bokeh, all seeded', () => {
  const { width: w, height: h } = CREED.image;
  const hy = h * CREED.image.horizonShare;
  const sea = seaMotes(w, h);
  assert.deepEqual(seaMotes(w, h), sea, 'seeded');
  assert.ok(sea.length > CREED.image.sea.count / 2 && sea.length <= CREED.image.sea.count);
  for (const m of sea) assert.ok(m.x >= 0 && m.x <= w && m.y >= hy && m.y <= h && m.r > 0 && m.alpha > 0);
  for (let i = 1; i < sea.length; i++) assert.ok(sea[i - 1].t >= sea[i].t, 'far ones painted first');
  const mean = (l, f) => l.reduce((s, m) => s + f(m), 0) / l.length;
  const far = sea.filter((m) => m.t > 0.8), near = sea.filter((m) => m.t < 0.2);
  assert.ok(mean(near, (m) => m.r) > 3 * mean(far, (m) => m.r), 'near motes are bigger');
  assert.ok(mean(far, (m) => m.y) < hy + (h - hy) * 0.2, 'far motes hug the horizon');
  assert.equal(hazeBlobs(w, h).length, CREED.image.haze.count);
  assert.equal(bokehDiscs(w, h).length, CREED.image.bokeh.count);
  const calls = [];
  const ctx = new Proxy({}, { get: (_, k) => (k in ctx ? undefined : (...a) => { calls.push(k); return { addColorStop() {} }; }), set: () => true });
  paintCreedImage(ctx);
  assert.ok(calls.filter((c) => c === 'arc').length >= 2 * sea.length);
});

test('the word is STENCIL in pale gold across the top; the mark is the gold crest, wears the accent and has a favicon', () => {
  const lines = wordLines(1024, 768);
  assert.equal(lines.length, 7);
  assert.ok(lines.every((l) => l.points.every((p) => p.y < 768 * 0.25)), 'the word sits across the top');
  assert.ok(lines.every((l) => l.locked && l.fillColor === CREED.word.colors[0] && l.color === CREED.word.stroke));
  assert.match(CREED_LOGO.inner, /%1/);
  assert.match(creedLogoArt(CREED_LOGO.inner, '#ff8800'), /fill="#ff8800"/);
  assert.match(creedLogoArt(CREED_LOGO.inner, null), /fill="#2563eb"/);
  const art = creedLogoArt(CREED_LOGO.inner, null);
  assert.doesNotMatch(art, /%2/);
  assert.equal(art.split(CREST_PATHS).length, 3, 'the crest twice: its glow and its gold body');
  assert.match(art, /fill="url\(#crGold\)"/);
  assert.match(creedFavicon('#123456'), /^<svg [^>]*viewBox="0 0 64 64"[^>]*>.*#123456/);
});
