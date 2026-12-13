// The webcore skin (lib/webcore/, the StencilSkin pre-paint half in lib/prefs/shellPrefs.js):
// its palette and hold rules pinned to the browser's, the gate, the pixel art and the hold.
import test, { mock } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { loadAccent } from '../../helpers/accentSandbox.js';
import { heldSkin, wireSkinHold } from '../../../src/lib/skin/hold.js';
import { installSkins, loadSkinPainters } from '../../../src/lib/skin/install.js';
import { HEX, fakePage } from '../../helpers/aquaPage.js';
import { HOLD_MS } from '../../../src/lib/logo/stageRules.js';
import { pixelArt, pixelIconSvg, hasPixelIcon } from '../../../src/lib/webcore/icons.js';

await loadSkinPainters('webcore');   // fetched on a skin's first wear; here, before the pages are built

const read = (rel) => readFileSync(new URL(rel, import.meta.url), 'utf8');
const json = (rel) => JSON.parse(read(rel));

// The --wc-* declarations of one `selector { … }` block.
const wcTokens = (css, selector) => {
  const at = css.indexOf(`${selector} {`);
  const body = css.slice(at, css.indexOf('\n}', at));
  return Object.fromEntries([...body.matchAll(/(--wc-[a-z-]+):\s*(#[0-9a-f]{6});/g)].map((m) => [m[1], m[2]]));
};

test('the palette is the browser skin\'s, value for value, on both faces', () => {
  const css = read('../../../src/lib/webcore/tokens.css');
  const { tokens } = json('../../../../common/config/webcore.json');
  assert.deepEqual(wcTokens(css, ':root[data-skin="webcore"]'), tokens.light);
  assert.deepEqual(wcTokens(css, ':root[data-skin="webcore"][data-theme="dark"]'), tokens.dark);
});

const fakeWin = (accent, motion, custom = '') => ({
  StencilAccent: { get: () => accent }, StencilMotion: { get: () => motion },
  StencilSkin: { on: false, get() { return this.on; }, set(v) { this.on = v; return v; } },
  document: { documentElement: { style: { getPropertyValue: () => custom } } },
});

// [accent, stored motion, custom hex, allowed]: the browser table's webcore row and its neighbours.
const HOLD_CASES = Object.freeze([
  ['grey', 'none', '', true],
  ['violet', 'none', '', false],
  ['grey', 'particles', '', false],
  ['grey', 'slide', '', false],
  ['grey', 'none', '#64748b', false],
]);

const holdAllowed = (win) => heldSkin(win) === 'webcore';

test('the hold toggles only where the browser\'s opens its webcore row', () => {
  for (const [accent, motion, custom, allowed] of HOLD_CASES)
    assert.equal(holdAllowed(fakeWin(accent, motion, custom)), allowed, `${accent} + ${motion} + '${custom}'`);
  assert.equal(heldSkin({}), null, 'no pre-paint facades, no skin');
});

test('the hold reads the user\'s own mode, not the skin\'s stillness', () => {
  const win = fakeWin('grey', 'none');
  win.StencilMotion.stored = () => 'water';
  assert.equal(holdAllowed(win), false);
});

test('pixel art: the mark\'s ring wears the accent, the dark face re-inks the ink', () => {
  assert.ok(hasPixelIcon('logo') && hasPixelIcon('gear'));
  assert.equal(pixelArt('sidebar'), '', 'an extension-only glyph has no pixel twin');
  assert.match(pixelArt('logo', { accent: '#64748b' }), /fill="#64748b"/);
  assert.notEqual(pixelArt('plus', { dark: true }), pixelArt('plus'));
  assert.match(pixelIconSvg('logo', {}, 16), /^<svg [^>]*viewBox="0 0 16 16" width="16"/);
});

test('StencilSkin: the word stores still and Gray as the user\'s own; a reopen keeps the skin and them', () => {
  const page = loadAccent({ stored: { stencil_motion: 'water', stencil_accent: 'violet' } });
  assert.equal(page.dataSkin(), null);
  page.skin.set(true);
  assert.equal(page.dataSkin(), 'webcore');
  assert.equal(page.store.get('stencil_skin'), 'webcore');
  assert.equal(page.store.get('stencil_motion'), 'none');
  assert.equal(page.store.get('stencil_accent'), 'grey');
  const reopened = loadAccent({ stored: Object.fromEntries(page.store) });
  assert.equal(reopened.dataSkin(), 'webcore', 'stamped before paint');
  assert.equal(reopened.motion.get(), 'none', 'still after the reopen');
  assert.equal(reopened.dataMotion(), 'none');
  assert.equal(reopened.dataAccent(), 'grey', 'and Gray');
  reopened.skin.set(false);
  assert.equal(reopened.motion.get(), 'none', 'off on another launch keeps them: they are the user\'s');
  reopened.store.set('stencil_skin', 'webcore');
  reopened.fireStorage('stencil_skin');
  assert.equal(reopened.dataSkin(), 'webcore', 'another page turned it on');
});

test('a mode an earlier build parked under the skin is the user\'s again on open', () => {
  const page = loadAccent({ stored: { stencil_skin: 'webcore', stencil_motion: 'none', stencil_motion_held: 'fire' } });
  assert.equal(page.dataSkin(), 'webcore');
  assert.equal(page.motion.get(), 'fire');
  assert.equal(page.dataMotion(), 'fire');
  assert.equal(page.store.get('stencil_motion'), 'fire');
  assert.equal(page.store.get('stencil_motion_held'), '');
});

// Just enough of an element for the hold: listeners by type, fired by hand.
const fakeWrap = () => {
  const on = new Map();
  return {
    addEventListener: (t, fn) => { if (!on.has(t)) on.set(t, new Set()); on.get(t).add(fn); },
    removeEventListener: (t, fn) => on.get(t)?.delete(fn),
    fire: (t, e = {}) => { for (const fn of [...(on.get(t) || [])]) fn({ button: 0, clientX: 5, clientY: 5,
      preventDefault() { this.prevented = true; }, stopImmediatePropagation() {}, ...e }); },
    count: (t) => on.get(t)?.size ?? 0,
  };
};

test('a still press held for HOLD_MS flips the skin and eats the release\'s click', () => {
  mock.timers.enable({ apis: ['setTimeout'] });
  try {
    const win = fakeWin('grey', 'none'), wrap = fakeWrap();
    wireSkinHold(wrap, { win });
    wrap.fire('pointerdown');
    mock.timers.tick(HOLD_MS - 1);
    assert.equal(win.StencilSkin.on, false);
    mock.timers.tick(1);
    assert.equal(win.StencilSkin.on, true);
    wrap.fire('pointerup');
    assert.equal(wrap.count('click'), 1, 'the swallow waits for the click');

    const short = fakeWrap();
    wireSkinHold(short, { win });
    short.fire('pointerdown');
    mock.timers.tick(HOLD_MS / 2);
    short.fire('pointerup');
    mock.timers.tick(HOLD_MS);
    assert.equal(win.StencilSkin.on, true, 'a short press is a click, not a hold');

    short.fire('pointerdown');
    short.fire('pointermove', { clientX: 40 });
    mock.timers.tick(HOLD_MS);
    assert.equal(win.StencilSkin.on, true, 'a press that drifts is a drag');

    const barred = fakeWin('violet', 'none'), other = fakeWrap();
    wireSkinHold(other, { win: barred });
    other.fire('pointerdown');
    mock.timers.tick(HOLD_MS);
    assert.equal(barred.StencilSkin.on, false, 'outside grey + None the hold does nothing');
  } finally {
    mock.timers.reset();
  }
});

test('off on the same page gives back what the word replaced', () => {
  const page = loadAccent({ stored: { stencil_motion: 'water', stencil_accent: 'violet' } });
  page.skin.set(true);
  assert.equal(page.motion.get(), 'none');
  assert.equal(page.dataMotion(), 'none');
  page.skin.set(false);
  assert.equal(page.motion.get(), 'water');
  assert.equal(page.dataMotion(), 'water');
  assert.equal(page.store.get('stencil_accent'), 'violet');
});

test('a mode already None stays None, and a pick under the skin is kept', () => {
  const still = loadAccent({ stored: { stencil_motion: 'none' } });
  still.skin.set(true);
  still.skin.set(false);
  assert.equal(still.motion.get(), 'none');

  const picked = loadAccent({ stored: { stencil_motion: 'fire', stencil_accent: 'violet' } });
  picked.skin.set(true);
  picked.motion.set('slide');
  picked.accent.set('grass');
  picked.skin.set(false);
  assert.equal(picked.motion.get(), 'slide', 'the user\'s own pick stands');
  assert.equal(picked.store.get('stencil_accent'), 'grass');
});

// StencilAccent.previewAccent writes only data-accent (lib/accent/accent.js): the ring, the mark and
// the favicon follow it live and come back with the worn accent (browser ui/accent/shownAccent.js).
test('installSkins: a previewed accent repaints the ring and the mark, and its end puts them back', () => {
  const p = fakePage('webcore');
  try {
    installSkins(p.doc, p.win);
    assert.equal(p.root.style.getPropertyValue('--wc-focus'), HEX.blue);
    const worn = p.link.href;
    p.root.setAttribute('data-accent', 'green');
    p.fire();
    assert.equal(p.root.style.getPropertyValue('--wc-focus'), HEX.green, 'the hover ring wears the preview');
    assert.notEqual(p.link.href, worn, 'so does the pixel mark in the tab');
    p.root.setAttribute('data-accent', 'blue');
    p.fire();
    assert.equal(p.root.style.getPropertyValue('--wc-focus'), HEX.blue);
    assert.equal(p.link.href, worn);
  } finally { p.restore(); }
});

// The skin keeps on from page to page: each open wears its motion, as the browser's session does, unless the user
// picked one under it in Options.
test('a page opened under a skin wears its motion, unless the user picked one under it', () => {
  const drifted = loadAccent({ stored: { stencil_skin: 'feelstencil', stencil_motion: 'particles', stencil_skin_motion_pick: '' } });
  assert.equal(drifted.motion.get(), 'transition');
  assert.equal(drifted.dataMotion(), 'transition');
  const kept = loadAccent({ stored: { stencil_skin: 'feelstencil', stencil_motion: 'particles' } });
  assert.equal(kept.motion.get(), 'particles', 'a motion chosen before picks were kept is the user\'s own');
  assert.equal(kept.store.get('stencil_skin_motion_pick'), 'feelstencil', 'and is kept as a pick from then on');
  const picked = loadAccent({ stored: { stencil_skin: 'feelstencil', stencil_motion: 'particles', stencil_skin_motion_pick: 'feelstencil' } });
  assert.equal(picked.motion.get(), 'particles', 'the user\'s pick under it stands');
  const other = loadAccent({ stored: { stencil_skin: 'retrowave', stencil_motion: 'particles', stencil_skin_motion_pick: 'feelstencil' } });
  assert.equal(other.motion.get(), 'neon', 'a pick under another skin does not');
});
