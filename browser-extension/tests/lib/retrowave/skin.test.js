// The retrowave skin on an extension page (lib/retrowave/, the StencilSkin half in lib/prefs/shellPrefs.js): its word
// stores Neon, Violet and the dark face and gives them back, the hold opens it where the browser's row does, every
// glyph becomes a neon tube and the mark the night panel, and the lamps start and stop with the skin.
import test from 'node:test';
import assert from 'node:assert/strict';
import { loadAccent } from '../../helpers/accentSandbox.js';
import { heldShow, heldSkin } from '../../../src/lib/skin/hold.js';
import { installSkins } from '../../../src/lib/skin/install.js';
import { fakePage } from '../../helpers/aquaPage.js';
import { RETROWAVE, retrowaveIconArt, retrowaveFavicon, hasRetrowaveIcon } from '../../../src/lib/retrowave/rules.js';
import { swapRetrowaveIcons } from '../../../src/lib/retrowave/skin.js';

test('the word stores Neon, Violet and dark as the user\'s own; off gives back all three', () => {
  const page = loadAccent({ stored: { stencil_motion: 'water', stencil_accent: 'grass', stencil_theme: 'light' } });
  assert.equal(page.skin.retrowave.set(true), true);
  assert.equal(page.dataSkin(), 'retrowave');
  assert.equal(page.store.get('stencil_motion'), RETROWAVE.look.motion.mode);
  assert.equal(page.store.get('stencil_accent'), RETROWAVE.look.accent);
  assert.equal(page.dataTheme(), 'dark');
  page.skin.retrowave.set(false);
  assert.equal(page.dataSkin(), null);
  assert.equal(page.motion.get(), 'water');
  assert.equal(page.store.get('stencil_accent'), 'grass');
  assert.equal(page.theme.get(), 'light');
  assert.equal(page.dataTheme(), 'light');
});

test('a face already dark is left alone both ways, and a face picked under the skin stands', () => {
  const dark = loadAccent({ stored: { stencil_theme: 'system' }, prefersDark: true });
  dark.skin.retrowave.set(true);
  assert.equal(dark.theme.get(), 'system', 'already dark: the mode is not rewritten');
  dark.skin.retrowave.set(false);
  assert.equal(dark.theme.get(), 'system');
  const picked = loadAccent({ stored: { stencil_theme: 'light' } });
  picked.skin.retrowave.set(true);
  picked.theme.set('light');
  picked.skin.retrowave.set(false);
  assert.equal(picked.theme.get(), 'light');
  assert.equal(picked.dataTheme(), 'light');
});

test('one skin at a time: aqua on gives retrowave\'s face back first', () => {
  const page = loadAccent({ stored: { stencil_theme: 'light', stencil_motion: 'fire' } });
  page.skin.retrowave.set(true);
  page.skin.aqua.set(true);
  assert.equal(page.dataSkin(), 'aqua');
  assert.equal(page.theme.get(), 'light');
  assert.equal(page.skin.retrowave.get(), false);
});

const holdWin = (accent, motion, theme) => ({
  StencilAccent: { get: () => accent }, StencilMotion: { get: () => motion }, StencilSkin: { aqua: { get: () => false } },
  document: { documentElement: { style: { getPropertyValue: () => '' }, getAttribute: (k) => (k === 'data-theme' ? theme : null) } },
});

test('the hold opens retrowave on Violet, Neon and dark, the page\'s motion standing for its drawing', () => {
  assert.equal(heldSkin(holdWin('violet', 'neon', 'dark')), 'retrowave');
  assert.equal(heldShow(holdWin('violet', 'neon', 'light')), 'neonOn', 'by day the neon show');
  assert.equal(heldShow(holdWin('violet', 'fire', 'dark')), 'neonOn', 'another motion: the neon show');
  assert.equal(heldSkin(holdWin('blue', 'neon', 'dark')), null);
});

test('a glyph is a three-layer tube in its own colour; a name the line-art lacks gets none', () => {
  const art = retrowaveIconArt('gear');
  assert.match(art, /^<g class="rw-neon"/);
  assert.equal((art.match(/<g stroke|<g style/g) || []).length, 3, 'halo, tube, core');
  assert.equal(retrowaveIconArt('no-such-glyph'), '');
  assert.equal(hasRetrowaveIcon('gear'), true);
  assert.match(retrowaveFavicon('#123456'), /stop-color="#123456"/, 'the sky wears the accent');
});

// Timers the lamps hold, counted live so a stop is seen to clear them.
const liveTimers = () => {
  const real = { set: globalThis.setTimeout, clear: globalThis.clearTimeout }, live = new Set();
  globalThis.setTimeout = (fn, ms) => { const id = real.set(fn, ms); live.add(id); return id; };
  globalThis.clearTimeout = (id) => { live.delete(id); real.clear(id); };
  return { live, restore: () => { globalThis.setTimeout = real.set; globalThis.clearTimeout = real.clear; } };
};

test('installSkins: the glyphs and the mark go neon, the lamps run, and an off puts every one back', () => {
  const t = liveTimers();
  const p = fakePage('retrowave', { accent: 'blue' });
  p.doc.styleSheets = [];
  p.doc.defaultView = p.win;
  p.win.MutationObserver.prototype.disconnect = () => {};
  try {
    const dispose = installSkins(p.doc, p.win);
    assert.match(p.gears[0].innerHTML, /rw-neon/);
    assert.equal(p.logo.getAttribute('viewBox'), '0 0 64 64');
    assert.match(p.logo.innerHTML, /stencilRwSky/);
    assert.match(decodeURIComponent(p.link.href), /stencilRwSky/, 'the favicon is the night mark');
    assert.equal(t.live.size, 1, 'one lamp beat waiting');
    p.root.removeAttribute('data-skin');
    p.fire();
    assert.equal(p.gears[0].innerHTML, '<circle/>');
    assert.equal(p.logo.innerHTML, '<rect id="own"/>');
    assert.equal(t.live.size, 0, 'the lamps stopped with the skin');
    p.root.setAttribute('data-skin', 'retrowave');
    p.fire();
    assert.equal(t.live.size, 1, 'back on, one beat again');
    dispose();
    assert.equal(t.live.size, 0, 'a dispose stops them too');
  } finally { p.restore(); t.restore(); }
});

test('a mark worn without a viewBox goes back without one', () => {
  const p = fakePage('retrowave');
  try {
    p.logo.removeAttribute('viewBox');
    swapRetrowaveIcons(p.doc.body, true, '#8b5cf6');
    assert.equal(p.logo.getAttribute('viewBox'), '0 0 64 64');
    swapRetrowaveIcons(p.doc.body, false);
    assert.equal(p.logo.getAttribute('viewBox'), null);
    assert.equal(p.logo.innerHTML, '<rect id="own"/>');
    assert.equal(p.gears[0].getAttribute('viewBox'), '0 0 24 24', 'a tube keeps its own grid');
  } finally { p.restore(); }
});
