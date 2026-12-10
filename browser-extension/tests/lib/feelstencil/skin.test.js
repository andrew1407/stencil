// The feelstencil skin on an extension page (lib/feelstencil/, the StencilSkin half in lib/prefs/shellPrefs.js): its word
// stores Transition, Grass and the light face and gives them back, the hold opens it where the browser's row does, the
// tile colour and its ink ride on <html>, every glyph turns a flat pictogram on the 24 grid, the light goes in behind
// the page and an off puts every one back.
import test from 'node:test';
import assert from 'node:assert/strict';
import { loadAccent } from '../../helpers/accentSandbox.js';
import { heldShow, heldSkin } from '../../../src/lib/skin/hold.js';
import { installSkins } from '../../../src/lib/skin/install.js';
import { fakePage } from '../../helpers/aquaPage.js';
import { FEELSTENCIL, OFF_TOAST, tileHex, tileInk, feelStencilFavicon } from '../../../src/lib/feelstencil/rules.js';
import { feelStencilIconArt, hasFeelStencilIcon } from '../../../src/lib/feelstencil/icons.js';
import { TILE_VAR, ON_TILE_VAR, ON_TILE_SHADOW_VAR } from '../../../src/lib/feelstencil/skin.js';
import { ON_ACCENT_DARK } from '../../../src/lib/accent/ink.js';

test('the word stores Transition, Grass and light as the user\'s own; off gives back all three', () => {
  const page = loadAccent({ stored: { stencil_motion: 'fire', stencil_accent: 'crimson', stencil_theme: 'dark' } });
  assert.equal(page.skin.feelstencil.set(true), true);
  assert.equal(page.dataSkin(), 'feelstencil');
  assert.equal(page.store.get('stencil_motion'), FEELSTENCIL.look.motion.mode);
  assert.equal(page.store.get('stencil_accent'), FEELSTENCIL.look.accent);
  assert.equal(page.dataTheme(), FEELSTENCIL.look.theme);
  page.skin.feelstencil.set(false);
  assert.equal(page.dataSkin(), null);
  assert.equal(page.motion.get(), 'fire');
  assert.equal(page.store.get('stencil_accent'), 'crimson');
  assert.equal(page.theme.get(), 'dark');
});

test('one skin at a time: playstencil on gives feelstencil\'s look back first', () => {
  const page = loadAccent({ stored: { stencil_theme: 'dark', stencil_motion: 'slide', stencil_accent: 'crimson' } });
  page.skin.feelstencil.set(true);
  page.skin.playstencil.set(true);
  assert.equal(page.dataSkin(), 'playstencil');
  assert.equal(page.skin.feelstencil.get(), false);
  page.skin.playstencil.set(false);
  assert.equal(page.motion.get(), 'slide');
  assert.equal(page.store.get('stencil_accent'), 'crimson');
});

const holdWin = (accent, motion, theme) => ({
  StencilAccent: { get: () => accent }, StencilMotion: { get: () => motion }, StencilSkin: { aqua: { get: () => false } },
  document: { documentElement: { style: { getPropertyValue: () => '' }, getAttribute: (k) => (k === 'data-theme' ? theme : null) } },
});

test('the hold opens feelstencil on Grass alone under Transition on the light face', () => {
  assert.equal(heldShow(holdWin('grass', 'transition', 'light')), 'feelStencil');
  assert.equal(heldSkin(holdWin('grass', 'transition', 'light')), 'feelstencil');
  assert.equal(heldShow(holdWin('green', 'transition', 'light')), 'makeItSmall', 'Green is the shrink show');
  assert.equal(heldSkin(holdWin('green', 'transition', 'light')), null);
  assert.equal(heldShow(holdWin('grass', 'transition', 'dark')), 'makeItSmall', 'on the dark face it is the shrink show');
  assert.equal(heldSkin(holdWin('grass', 'slide', 'light')), null);
});

test('the tile is the pick and its ink turns dark where white cannot be read; the S keeps off the silver orb', () => {
  assert.equal(tileHex(' #16A34A '), '#16a34a');
  assert.equal(tileHex('grass'), null);
  assert.equal(tileInk('#16a34a'), '#ffffff');
  assert.equal(tileInk('#ffffff'), ON_ACCENT_DARK);
  assert.match(feelStencilFavicon('#16a34a'), /stroke="#16a34a"/);
  assert.match(feelStencilFavicon('#ffffff'), new RegExp(`stroke="${ON_ACCENT_DARK}"`));
  assert.match(OFF_TOAST, /^FeelStencil off/);
});

test('a glyph is a flat pictogram; a dozen are solid', () => {
  assert.match(feelStencilIconArt('gear'), /class="fl-solid"/);
  assert.match(feelStencilIconArt('sidebar'), /class="fl-line"/);
  assert.equal(feelStencilIconArt('no-such-glyph'), '');
  assert.equal(hasFeelStencilIcon('pin'), true);
  assert.equal(hasFeelStencilIcon('no-such-glyph'), false);
});

const withSky = (p) => {
  const kids = p.doc.body.children;
  p.doc.body.insertBefore = (n) => { n.parent = p.doc.body; kids.unshift(n); n.remove = () => kids.splice(kids.indexOf(n), 1); return n; };
  return () => kids.filter((k) => k.className === 'fl-sky');
};

test('installSkins: the tile colour, the light, the pictograms and the orb go on; an off takes every one back', () => {
  const p = fakePage('feelstencil', { accent: 'green' });
  p.win.MutationObserver.prototype.disconnect = () => {};
  const skies = withSky(p);
  try {
    const dispose = installSkins(p.doc, p.win);
    assert.equal(p.root.style.getPropertyValue(TILE_VAR), '#16a34a');
    assert.equal(p.root.style.getPropertyValue(ON_TILE_VAR), '#ffffff');
    assert.match(p.root.style.getPropertyValue(ON_TILE_SHADOW_VAR), /rgba\(0, 0, 0/);
    assert.equal(skies().length, 1, 'one light layer behind the page');
    assert.deepEqual(skies()[0].children.map((c) => c.className), ['fl-sky-floor', 'fl-sky-sweep']);
    assert.match(p.gears[0].innerHTML, /class="fl-solid"/, 'the cog redrawn solid');
    assert.match(p.plain.innerHTML, /class="fl-line"/);
    assert.match(p.logo.innerHTML, /#16a34a/, 'the S in the tile colour');
    p.root.removeAttribute('data-skin');
    p.fire();
    assert.equal(skies().length, 0, 'the off takes the light out');
    for (const v of [TILE_VAR, ON_TILE_VAR, ON_TILE_SHADOW_VAR]) assert.equal(p.root.style.getPropertyValue(v), '', v);
    assert.equal(p.gears[0].innerHTML, '<circle/>');
    assert.equal(p.logo.innerHTML, '<rect id="own"/>');
    p.root.setAttribute('data-skin', 'feelstencil');
    p.fire();
    p.fire();
    assert.equal(skies().length, 1, 'a re-wear replaces the light, never adds a second');
    dispose();
    assert.equal(skies().length, 0, 'the dispose takes it out too');
  } finally { p.restore(); }
});
