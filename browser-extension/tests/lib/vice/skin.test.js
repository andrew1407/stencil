// The vice skin on an extension page (lib/vice/, the StencilSkin half in lib/prefs/shellPrefs.js): its word stores
// Neon, Pink and the dark face and gives them back, the hold opens it where the browser's row does, every glyph the
// table has becomes a weapon card on the 32 grid and the mark the script S, and an off puts every one back.
import test from 'node:test';
import assert from 'node:assert/strict';
import { loadAccent } from '../../helpers/accentSandbox.js';
import { heldShow, heldSkin } from '../../../src/lib/skin/hold.js';
import { installSkins } from '../../../src/lib/skin/install.js';
import { fakePage } from '../../helpers/aquaPage.js';
import { VICE, OFF_TOAST, viceIconArt, viceFavicon, hasViceIcon } from '../../../src/lib/vice/rules.js';
import { swapViceIcons } from '../../../src/lib/vice/skin.js';

test('the word stores Neon, Pink and dark as the user\'s own; off gives back all three', () => {
  const page = loadAccent({ stored: { stencil_motion: 'water', stencil_accent: 'grass', stencil_theme: 'light' } });
  assert.equal(page.skin.vice.set(true), true);
  assert.equal(page.dataSkin(), 'vice');
  assert.equal(page.store.get('stencil_motion'), VICE.look.motion.mode);
  assert.equal(page.store.get('stencil_accent'), VICE.look.accent);
  assert.equal(page.dataTheme(), VICE.look.theme);
  page.skin.vice.set(false);
  assert.equal(page.dataSkin(), null);
  assert.equal(page.motion.get(), 'water');
  assert.equal(page.store.get('stencil_accent'), 'grass');
  assert.equal(page.theme.get(), 'light');
});

test('one skin at a time: retrowave on gives vice\'s look back first', () => {
  const page = loadAccent({ stored: { stencil_theme: 'light', stencil_motion: 'fire', stencil_accent: 'grass' } });
  page.skin.vice.set(true);
  page.skin.retrowave.set(true);
  assert.equal(page.dataSkin(), 'retrowave');
  assert.equal(page.skin.vice.get(), false);
  page.skin.retrowave.set(false);
  assert.equal(page.theme.get(), 'light');
  assert.equal(page.store.get('stencil_accent'), 'grass');
});

const holdWin = (accent, motion, theme) => ({
  StencilAccent: { get: () => accent }, StencilMotion: { get: () => motion }, StencilSkin: { aqua: { get: () => false } },
  document: { documentElement: { style: { getPropertyValue: () => '' }, getAttribute: (k) => (k === 'data-theme' ? theme : null) } },
});

test('the hold opens vice on Pink, Neon and dark, the page\'s motion standing for its drawing; less is pinkVibe', () => {
  assert.equal(heldSkin(holdWin('pink', 'neon', 'dark')), 'vice');
  assert.equal(heldShow(holdWin('pink', 'neon', 'light')), 'pinkVibe');
  assert.equal(heldShow(holdWin('pink', 'fire', 'dark')), 'pinkVibe');
  assert.equal(heldSkin(holdWin('pink', 'fire', 'dark')), null, 'pink paints an image: no skin');
});

test('a glyph is a weapon card with a sheen of its own; a name the table lacks gets none', () => {
  const a = viceIconArt('gear'), b = viceIconArt('gear');
  assert.match(a, /<linearGradient id="vc\d+"/);
  assert.match(a, /<g class="vc-card"/);
  assert.notEqual(a.match(/id="(vc\d+)"/)[1], b.match(/id="(vc\d+)"/)[1], 'each copy mints its own gradient');
  assert.equal(viceIconArt('no-such-glyph'), '');
  assert.equal(hasViceIcon('gear'), true);
  assert.match(viceFavicon('#123456'), /stroke="#123456"/, 'the S wears the accent');
  assert.match(OFF_TOAST, /^Vice off/);
});

test('installSkins: the cards and the mark go on, an off puts every one back with its own paint', () => {
  const p = fakePage('vice', { accent: 'blue' });
  p.win.MutationObserver.prototype.disconnect = () => {};
  try {
    const dispose = installSkins(p.doc, p.win);
    assert.match(p.gears[0].innerHTML, /vc-card/);
    assert.equal(p.gears[0].getAttribute('viewBox'), '0 0 32 32');
    assert.equal(p.gears[0].getAttribute('stroke'), null, 'the line-art paint set aside');
    assert.equal(p.plain.innerHTML, '<rect/>', 'a glyph the table lacks keeps its line-art');
    assert.equal(p.logo.getAttribute('viewBox'), '0 0 64 64');
    assert.match(p.logo.innerHTML, /stroke="#2563eb"/, 'the S in the accent on screen');
    assert.match(decodeURIComponent(p.link.href), /M43\.5 17C40/, 'the favicon is the script mark');
    p.root.removeAttribute('data-skin');
    p.fire();
    assert.equal(p.gears[0].innerHTML, '<circle/>');
    assert.equal(p.gears[0].getAttribute('viewBox'), '0 0 24 24');
    assert.equal(p.gears[0].getAttribute('stroke'), 'currentColor');
    assert.equal(p.logo.innerHTML, '<rect id="own"/>');
    dispose();
  } finally { p.restore(); }
});

test('a re-tint repaints the mark alone; the cards keep their sheen', () => {
  const p = fakePage('vice');
  try {
    swapViceIcons(p.doc.body, true, '#111111');
    const card = p.gears[0].innerHTML;
    swapViceIcons(p.doc.body, true, '#222222', 'svg.logo');
    assert.match(p.logo.innerHTML, /stroke="#222222"/);
    assert.equal(p.gears[0].innerHTML, card);
    swapViceIcons(p.doc.body, false);
    assert.equal(p.logo.innerHTML, '<rect id="own"/>');
  } finally { p.restore(); }
});
