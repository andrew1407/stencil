// The playstencil skin on an extension page (lib/playstencil/, the StencilSkin half in lib/prefs/shellPrefs.js): its word
// stores Transition, Blue and the light face and gives them back, the hold opens it where the browser's row does, the
// ground rides on <html> (a pale one flagged), every glyph turns bold white on the 24 grid, the sky goes in behind the
// page and an off puts every one back.
import test from 'node:test';
import assert from 'node:assert/strict';
import { loadAccent } from '../../helpers/accentSandbox.js';
import { heldShow, heldSkin } from '../../../src/lib/skin/hold.js';
import { installSkins } from '../../../src/lib/skin/install.js';
import { fakePage } from '../../helpers/aquaPage.js';
import { PLAYSTENCIL, OFF_TOAST, PALE_INK, groundHex, isPale, playStencilFavicon, sparkleAt, sparkleSeeds, strandPoints,
  WAVE } from '../../../src/lib/playstencil/rules.js';
import { playStencilIconArt, hasPlayStencilIcon } from '../../../src/lib/playstencil/icons.js';
import { GROUND_VAR, PALE_ATTR } from '../../../src/lib/playstencil/skin.js';

test('the word stores Transition, Blue and light as the user\'s own; off gives back all three', () => {
  const page = loadAccent({ stored: { stencil_motion: 'fire', stencil_accent: 'grass', stencil_theme: 'dark' } });
  assert.equal(page.skin.playstencil.set(true), true);
  assert.equal(page.dataSkin(), 'playstencil');
  assert.equal(page.store.get('stencil_motion'), PLAYSTENCIL.look.motion.mode);
  assert.equal(page.store.get('stencil_accent'), PLAYSTENCIL.look.accent);
  assert.equal(page.dataTheme(), PLAYSTENCIL.look.theme);
  page.skin.playstencil.set(false);
  assert.equal(page.dataSkin(), null);
  assert.equal(page.motion.get(), 'fire');
  assert.equal(page.store.get('stencil_accent'), 'grass');
  assert.equal(page.theme.get(), 'dark');
});

const holdWin = (accent, motion, theme, custom = '') => ({
  StencilAccent: { get: () => accent }, StencilMotion: { get: () => motion }, StencilSkin: { aqua: { get: () => false } },
  document: { documentElement: { style: { getPropertyValue: () => custom }, getAttribute: (k) => (k === 'data-theme' ? theme : null) } },
});

test('the hold opens playstencil on Blue or a custom White under Transition on the light face', () => {
  assert.equal(heldShow(holdWin('blue', 'transition', 'light')), 'playStencil');
  assert.equal(heldSkin(holdWin('blue', 'transition', 'light')), 'playstencil');
  assert.equal(heldSkin(holdWin('blue', 'transition', 'light', '#FFFFFF')), 'playstencil');
  assert.equal(heldShow(holdWin('blue', 'transition', 'dark', '#ffffff')), 'chaseMe', 'white on the dark face chases');
  assert.equal(heldSkin(holdWin('blue', 'transition', 'dark')), null);
  assert.equal(heldSkin(holdWin('blue', 'slide', 'light')), 'aqua');
});

test('the ground is the pick, a near-white pale; the mark inks grey on it; the off toast is the browser\'s', () => {
  assert.equal(groundHex(' #2563EB '), '#2563eb');
  assert.equal(groundHex('blue'), null);
  assert.equal(isPale('#ffffff'), true);
  assert.equal(isPale('#f0f4ff'), true);
  assert.equal(isPale('#2563eb'), false);
  assert.match(playStencilFavicon('#2563eb'), /fill="#2563eb"/);
  assert.match(playStencilFavicon('#ffffff'), new RegExp(PALE_INK));
  assert.match(OFF_TOAST, /^PlayStencil off/);
});

test('a frame is a function of time alone: the same strand and sparkle twice, every sparkle on the window', () => {
  const r = WAVE.ribbons[0];
  assert.deepEqual(strandPoints(r, 3, 2.5, 800, 600), strandPoints(r, 3, 2.5, 800, 600));
  assert.equal(strandPoints(r, 0, 0, 800, 600).length, WAVE.steps + 1);
  const seeds = sparkleSeeds();
  assert.equal(seeds.length, WAVE.sparkles.count);
  for (const s of seeds) {
    const p = sparkleAt(s, 7, 800, 600);
    assert.ok(p.x >= 0 && p.x <= 800 && p.alpha >= 0 && p.alpha <= 1, JSON.stringify(p));
  }
});

test('a glyph is bold white with a gradient of its own; a dozen are solid', () => {
  const a = playStencilIconArt('gear'), b = playStencilIconArt('gear');
  assert.match(a, /class="ps-solid"/);
  assert.notEqual(a.match(/id="(ps\d+)"/)[1], b.match(/id="(ps\d+)"/)[1], 'each copy mints its own gradient');
  assert.match(playStencilIconArt('sidebar'), /class="ps-line"/);
  assert.equal(playStencilIconArt('no-such-glyph'), '');
  assert.equal(hasPlayStencilIcon('sidebar'), true);
  assert.equal(hasPlayStencilIcon('no-such-glyph'), false);
});

const withSky = (p) => {
  const kids = p.doc.body.children;
  p.doc.body.insertBefore = (n) => { n.parent = p.doc.body; kids.unshift(n); n.remove = () => kids.splice(kids.indexOf(n), 1); return n; };
  return () => kids.filter((k) => k.className === 'ps-sky');
};

test('installSkins: the ground, the sky, the glyphs and the mark go on; an off takes every one back', () => {
  const p = fakePage('playstencil', { accent: 'blue', custom: '#ffffff' });
  p.win.MutationObserver.prototype.disconnect = () => {};
  const skies = withSky(p);
  try {
    const dispose = installSkins(p.doc, p.win);
    assert.equal(p.root.style.getPropertyValue(GROUND_VAR), '#ffffff');
    assert.equal(p.root.getAttribute(PALE_ATTR), '', 'white is a pale ground');
    assert.equal(skies().length, 1, 'one sky behind the page');
    assert.deepEqual(skies()[0].children.map((c) => c.className), ['ps-sky-sheen', 'ps-sky-wave']);
    assert.match(p.gears[0].innerHTML, /class="ps-solid"/, 'the cog redrawn solid');
    assert.match(p.plain.innerHTML, /class="ps-line"/, 'a line glyph in the heavier white stroke');
    assert.equal(p.gears[0].getAttribute('stroke'), null, 'the line-art\'s own paint set aside');
    assert.match(p.logo.innerHTML, new RegExp(PALE_INK), 'the mark inked grey on the pale ground');
    p.root.removeAttribute('data-skin');
    p.fire();
    assert.equal(skies().length, 0, 'the off takes the sky out');
    assert.equal(p.root.style.getPropertyValue(GROUND_VAR), '');
    assert.equal(p.root.getAttribute(PALE_ATTR), null);
    assert.equal(p.gears[0].innerHTML, '<circle/>');
    assert.equal(p.gears[0].getAttribute('stroke'), 'currentColor');
    assert.equal(p.logo.innerHTML, '<rect id="own"/>');
    p.root.setAttribute('data-skin', 'playstencil');
    p.fire();
    p.fire();
    assert.equal(skies().length, 1, 'a re-wear replaces the sky, never adds a second');
    dispose();
    assert.equal(skies().length, 0, 'the dispose takes it out too');
  } finally { p.restore(); }
});

test('installSkins: a motion pick that stills the page wears the sky again, so a flowing wave stops', () => {
  const p = fakePage('playstencil', { accent: 'blue' });
  p.win.MutationObserver.prototype.disconnect = () => {};
  const skies = withSky(p);
  const had = globalThis.StencilMotion;
  try {
    const dispose = installSkins(p.doc, p.win);
    const first = skies()[0];
    p.fire();
    assert.equal(skies()[0], first, 'nothing changed: the sky stands');
    globalThis.StencilMotion = { get: () => 'none', reduced: () => true };
    p.root.setAttribute('data-motion', 'none');
    p.fire();
    assert.equal(skies().length, 1);
    assert.notEqual(skies()[0], first, 'worn again, its loop read under the motion now in force');
    dispose();
  } finally { globalThis.StencilMotion = had; p.restore(); }
});
