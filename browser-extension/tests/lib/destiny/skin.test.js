// The destiny skin on an extension page (lib/destiny/, the StencilSkin half in lib/prefs/shellPrefs.js): its word
// stores Fire, Crimson and the dark face and gives them back, the hold opens it where the browser's row does, every
// glyph the rune table has becomes a silver emblem on the 24 grid and the mark the orb, and an off puts every one back.
import test from 'node:test';
import assert from 'node:assert/strict';
import { loadAccent } from '../../helpers/accentSandbox.js';
import { heldShow, heldSkin, drawingOf } from '../../../src/lib/skin/hold.js';
import { installSkins } from '../../../src/lib/skin/install.js';
import { fakePage } from '../../helpers/aquaPage.js';
import { DESTINY, OFF_TOAST, destinyIconArt, destinyFavicon, hasDestinyIcon } from '../../../src/lib/destiny/rules.js';
import { swapDestinyIcons } from '../../../src/lib/destiny/skin.js';

test('the word stores Fire, Crimson and dark as the user\'s own; off gives back all three', () => {
  const page = loadAccent({ stored: { stencil_motion: 'water', stencil_accent: 'grass', stencil_theme: 'light' } });
  assert.equal(page.skin.destiny.set(true), true);
  assert.equal(page.dataSkin(), 'destiny');
  assert.equal(page.store.get('stencil_motion'), DESTINY.look.motion.mode);
  assert.equal(page.store.get('stencil_accent'), DESTINY.look.accent);
  assert.equal(page.dataTheme(), DESTINY.look.theme);
  page.skin.destiny.set(false);
  assert.equal(page.dataSkin(), null);
  assert.equal(page.motion.get(), 'water');
  assert.equal(page.store.get('stencil_accent'), 'grass');
  assert.equal(page.theme.get(), 'light');
});

test('one skin at a time: creed on gives destiny\'s look back first', () => {
  const page = loadAccent({ stored: { stencil_theme: 'light', stencil_motion: 'slide', stencil_accent: 'grass' } });
  page.skin.destiny.set(true);
  page.skin.creed.set(true);
  assert.equal(page.dataSkin(), 'creed');
  assert.equal(page.skin.destiny.get(), false);
  page.skin.creed.set(false);
  assert.equal(page.motion.get(), 'slide');
  assert.equal(page.store.get('stencil_accent'), 'grass');
});

const holdWin = (accent, motion, theme) => ({
  StencilAccent: { get: () => accent }, StencilMotion: { get: () => motion }, StencilSkin: { aqua: { get: () => false } },
  document: { documentElement: { style: { getPropertyValue: () => '' }, getAttribute: (k) => (k === 'data-theme' ? theme : null) } },
});

test('the hold opens destiny on Crimson, Fire and dark; less is the firework', () => {
  assert.equal(heldSkin(holdWin('crimson', 'fire', 'dark')), 'destiny');
  assert.equal(heldShow(holdWin('crimson', 'fire', 'dark')), 'lookOfDestiny');
  assert.equal(heldShow(holdWin('crimson', 'fire', 'light')), 'firework');
  assert.equal(heldSkin(holdWin('crimson', 'fire', 'light')), null, 'the firework is a stage, not a skin');
  assert.equal(heldSkin(holdWin('crimson', 'water', 'dark')), null);
});

test('neon, transition and none keep their own drawing; every other motion draws particles', () => {
  assert.equal(drawingOf('neon'), 'neon');
  assert.equal(drawingOf('transition'), 'transition');
  assert.equal(drawingOf('none'), 'none');
  for (const mode of ['particles', 'water', 'fire', 'slide']) assert.equal(drawingOf(mode), 'particles', mode);
});

test('a glyph is a silver emblem with a sheen of its own; a name the table lacks gets none', () => {
  const a = destinyIconArt('gear'), b = destinyIconArt('gear');
  assert.match(a, /<linearGradient id="ds\d+"/);
  assert.notEqual(a.match(/id="(ds\d+)"/)[1], b.match(/id="(ds\d+)"/)[1], 'each copy mints its own gradient');
  assert.equal(hasDestinyIcon('gear'), true);
  assert.equal(hasDestinyIcon('sidebar'), true, 'the extension-only side panel glyph has an emblem of its own');
  assert.match(destinyIconArt('sidebar'), /class="ds-rune"/);
  assert.match(destinyFavicon('#123456'), /stop-color="#123456"/, 'the orb wears the accent');
  assert.match(OFF_TOAST, /^Destiny off/);
});

test('installSkins: the emblems and the orb go on, an off puts every one back with its own paint', () => {
  const p = fakePage('destiny', { accent: 'blue' });
  p.win.MutationObserver.prototype.disconnect = () => {};
  try {
    const dispose = installSkins(p.doc, p.win);
    assert.match(p.gears[0].innerHTML, /ds-rune|linearGradient id="ds/);
    assert.equal(p.gears[0].getAttribute('viewBox'), '0 0 24 24');
    assert.equal(p.gears[0].getAttribute('stroke'), null, 'the line-art paint set aside');
    assert.match(p.plain.innerHTML, /ds-rune/, 'the side panel glyph wears its emblem too');
    assert.equal(p.logo.getAttribute('viewBox'), '0 0 64 64');
    assert.match(p.logo.innerHTML, /stop-color="#2563eb"/, 'the orb in the accent on screen');
    assert.match(decodeURIComponent(p.link.href), /dsOrb/, 'the favicon is the orb');
    p.root.removeAttribute('data-skin');
    p.fire();
    assert.equal(p.gears[0].innerHTML, '<circle/>');
    assert.equal(p.gears[0].getAttribute('stroke'), 'currentColor');
    assert.equal(p.plain.innerHTML, '<rect/>', 'and gets its line-art back');
    assert.equal(p.logo.innerHTML, '<rect id="own"/>');
    dispose();
  } finally { p.restore(); }
});

test('a re-tint repaints the mark alone; the emblems keep their sheen', () => {
  const p = fakePage('destiny');
  try {
    swapDestinyIcons(p.doc.body, true, '#111111');
    const rune = p.gears[0].innerHTML;
    swapDestinyIcons(p.doc.body, true, '#222222', 'svg.logo');
    assert.match(p.logo.innerHTML, /stop-color="#222222"/);
    assert.equal(p.gears[0].innerHTML, rune);
    swapDestinyIcons(p.doc.body, false);
    assert.equal(p.logo.innerHTML, '<rect id="own"/>');
    assert.equal(p.gears[0].innerHTML, '<circle/>');
  } finally { p.restore(); }
});
