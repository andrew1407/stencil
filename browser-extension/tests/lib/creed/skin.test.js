// The creed skin on an extension page (lib/creed/, the StencilSkin half in lib/prefs/shellPrefs.js): its word stores
// Water, Aqua and the light face and gives them back, the hold opens it where the browser's row does, the sky goes in
// behind the page and comes out on an off, and the mark is the crest while the glyphs keep their line-art.
import test from 'node:test';
import assert from 'node:assert/strict';
import { loadAccent } from '../../helpers/accentSandbox.js';
import { heldShow, heldSkin } from '../../../src/lib/skin/hold.js';
import { installSkins } from '../../../src/lib/skin/install.js';
import { fakePage } from '../../helpers/aquaPage.js';
import { CREED, OFF_TOAST, creedFavicon } from '../../../src/lib/creed/rules.js';
import { swapCreedLogo } from '../../../src/lib/creed/skin.js';

test('the word stores Water, Aqua and light as the user\'s own; off gives back all three', () => {
  const page = loadAccent({ stored: { stencil_motion: 'fire', stencil_accent: 'grass', stencil_theme: 'dark' } });
  assert.equal(page.skin.creed.set(true), true);
  assert.equal(page.dataSkin(), 'creed');
  assert.equal(page.store.get('stencil_motion'), CREED.look.motion.mode);
  assert.equal(page.store.get('stencil_accent'), CREED.look.accent);
  assert.equal(page.dataTheme(), CREED.look.theme);
  page.skin.creed.set(false);
  assert.equal(page.dataSkin(), null);
  assert.equal(page.motion.get(), 'fire');
  assert.equal(page.store.get('stencil_accent'), 'grass');
  assert.equal(page.theme.get(), 'dark');
});

const holdWin = (accent, motion, theme) => ({
  StencilAccent: { get: () => accent }, StencilMotion: { get: () => motion }, StencilSkin: { aqua: { get: () => false } },
  document: { documentElement: { style: { getPropertyValue: () => '' }, getAttribute: (k) => (k === 'data-theme' ? theme : null) } },
});

test('the hold opens creed on Aqua, Water and light; on the dark face it is the water show', () => {
  assert.equal(heldShow(holdWin('aqua', 'water', 'light')), 'stencilCreed');
  assert.equal(heldSkin(holdWin('aqua', 'water', 'light')), 'creed');
  assert.equal(heldShow(holdWin('aqua', 'water', 'dark')), 'waterShow');
  assert.equal(heldSkin(holdWin('aqua', 'water', 'dark')), null, 'the water show is a stage, not a skin');
  assert.equal(heldShow(holdWin('blue', 'water', 'light')), 'waterShow', 'blue is the water show now');
});

test('the crest wears the accent; the off toast is the browser\'s', () => {
  assert.match(creedFavicon('#123456'), /#123456/);
  assert.match(OFF_TOAST, /^Creed off/);
});

// The fake page's body, able to take the sky in first and give it back.
const withSky = (p) => {
  const kids = p.doc.body.children;
  p.doc.body.insertBefore = (n) => { n.parent = p.doc.body; kids.unshift(n); n.remove = () => kids.splice(kids.indexOf(n), 1); return n; };
  return () => kids.filter((k) => k.className === 'cr-sky');
};

test('installSkins: the sky goes in and the crest on, an off takes both back out; the glyphs keep their line-art', () => {
  const p = fakePage('creed', { accent: 'blue' });
  p.win.MutationObserver.prototype.disconnect = () => {};
  const skies = withSky(p);
  try {
    const dispose = installSkins(p.doc, p.win);
    assert.equal(skies().length, 1, 'one sky behind the page');
    const sky = skies()[0];
    assert.deepEqual(sky.children.map((c) => c.className),
      ['cr-sky-sea', 'cr-sky-fog', 'cr-sky-glow', 'cr-sky-rise', 'cr-sky-rise cr-sky-near']);
    assert.match(sky.style.getPropertyValue('--cr-drift-motes'), /^url\("data:image\/svg\+xml/);
    assert.equal(sky.getAttribute('aria-hidden'), 'true');
    assert.equal(p.gears[0].innerHTML, '<circle/>', 'creed keeps the line-art');
    assert.equal(p.logo.getAttribute('viewBox'), '0 0 64 64');
    assert.match(p.logo.innerHTML, /#2563eb/, 'the crest in the accent on screen');
    assert.match(decodeURIComponent(p.link.href), /crSea/, 'the favicon is the crest');
    p.root.removeAttribute('data-skin');
    p.fire();
    assert.equal(skies().length, 0, 'the off takes the sky out');
    assert.equal(p.logo.innerHTML, '<rect id="own"/>');
    assert.equal(p.logo.getAttribute('viewBox'), '0 0 24 24');
    p.root.setAttribute('data-skin', 'creed');
    p.fire();
    p.fire();
    assert.equal(skies().length, 1, 'a re-wear replaces the sky, never adds a second');
    dispose();
    assert.equal(skies().length, 0, 'the dispose takes it out too');
  } finally { p.restore(); }
});

test('swapCreedLogo touches only the mark', () => {
  const p = fakePage('creed');
  try {
    swapCreedLogo(p.doc.body, true, '#111111');
    assert.match(p.logo.innerHTML, /#111111/);
    assert.equal(p.gears[0].innerHTML, '<circle/>');
    swapCreedLogo(p.doc.body, false);
    assert.equal(p.logo.innerHTML, '<rect id="own"/>');
  } finally { p.restore(); }
});
