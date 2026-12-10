// The options page's logo shows (src/options/secrets/): the browser's words, holds and
// stencil.EasterEggs, with the pink show left to the editor, and the notice's pinned art.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { SHOW_NAMES, SKINS, effectOf } from '../../../src/lib/logo/stageRules.js';
import { hasSkinSwitch } from '../../../src/lib/skin/switch.js';
import { SESSION_SKINS } from '../../../src/lib/skin/registry.js';
import { PAGE_SHOWS, heldShow, activateShow, showActive } from '../../../src/options/secrets/trigger.js';
import { matchTypedWord, typedLetter, isTypingTarget } from '../../../src/options/secrets/typedWords.js';
import { SECRET_EGG } from '../../../src/options/secrets/toast.js';
import { createEasterEggs } from '../../../src/options/secrets/easterEggs.js';

const json = (rel) => JSON.parse(readFileSync(new URL(rel, import.meta.url), 'utf8'));
const BROWSER = '../../../../common/config/';

test('the notice\'s egg and every skin\'s off line are the browser\'s own, a skin registered for each the shows name', () => {
  assert.equal(SECRET_EGG, json(`${BROWSER}svgArt.json`).secretEgg);
  assert.deepEqual(Object.keys(SESSION_SKINS).sort(), [...SKINS].sort());
  for (const [name, skin] of Object.entries(SESSION_SKINS)) {
    assert.equal(skin.offToast, json(`${BROWSER}${name}.json`).strings.off, name);
    assert.match(skin.favicon('#2563eb', false), /^<svg/, `${name} draws its mark`);
  }
});

test('every browser show runs here but pink, which paints an image', () => {
  assert.deepEqual(PAGE_SHOWS, SHOW_NAMES.filter((n) => n !== 'pinkVibe'));
  assert.ok(PAGE_SHOWS.includes('retrowave'), 'the retrowave skin is worn here too');
  assert.ok(PAGE_SHOWS.includes('beWiseNovice'), 'the vice skin is worn here too');
  assert.ok(PAGE_SHOWS.includes('lookOfDestiny'), 'the destiny skin is worn here too');
  assert.ok(PAGE_SHOWS.includes('stencilCreed'), 'the creed skin is worn here too');
  assert.ok(PAGE_SHOWS.includes('playStencil'), 'the playstencil skin is worn here too');
  assert.ok(PAGE_SHOWS.includes('feelStencil'), 'the feelstencil skin is worn here too');
  assert.equal(effectOf('pinkVibe'), 'pink');
  assert.equal(activateShow('pinkVibe'), false);
  assert.equal(showActive('pinkVibe'), false);
});

test('a skin shows here only with a switch on this page, and every shared skin has one', () => {
  for (const skin of SKINS) assert.equal(hasSkinSwitch(skin), true, `${skin}: its switch`);
  assert.equal(hasSkinSwitch('editorOnly'), false, 'a skin the shared table gains alone stays the editor\'s');
  assert.equal(hasSkinSwitch('constructor'), false);
});

test('a typed word is the show\'s name lower-cased, under any layout', () => {
  assert.equal(matchTypedWord('xxneonon'), 'neonOn');
  assert.equal(matchTypedWord('webcore'), 'webcore');
  assert.equal(matchTypedWord('bewisenovice'), 'beWiseNovice');
  assert.equal(matchTypedWord('lookofdestiny'), 'lookOfDestiny');
  assert.equal(matchTypedWord('stencilcreed'), 'stencilCreed');
  assert.equal(matchTypedWord('playstencil'), 'playStencil');
  assert.equal(matchTypedWord('feelstencil'), 'feelStencil');
  assert.equal(matchTypedWord('neono'), null);
  assert.equal(typedLetter({ key: 'т', code: 'KeyN' }), 'n');
  assert.equal(isTypingTarget({ tagName: 'INPUT', type: 'url' }), true);
  assert.equal(isTypingTarget({ tagName: 'INPUT', type: 'checkbox' }), false);
});

// The page's accent and motion as the pre-paint scripts publish them.
const withPage = (accent, motion, custom, fn) => {
  const saved = { d: globalThis.document, a: globalThis.StencilAccent, m: globalThis.StencilMotion, s: globalThis.StencilSkin };
  const attrs = new Map([['data-accent', accent]]);
  const skin = { on: false, get() { return this.on; }, set(v) { this.on = !!v; attrs.set('data-skin', v ? 'webcore' : null); return this.on; } };
  globalThis.document = {
    documentElement: { getAttribute: (k) => attrs.get(k) ?? null, style: { getPropertyValue: () => custom } },
    getElementById: () => null, querySelector: () => null, body: null,
  };
  globalThis.StencilAccent = { get: () => accent };
  globalThis.StencilMotion = { get: () => motion };
  globalThis.StencilSkin = skin;
  try { return fn(skin); } finally {
    globalThis.document = saved.d; globalThis.StencilAccent = saved.a;
    globalThis.StencilMotion = saved.m; globalThis.StencilSkin = saved.s;
  }
};

// [accent, motion, custom hex, show]: config/logoStage.json as the browser resolves it.
const HELD_CASES = Object.freeze([
  ['violet', 'none', '', 'neonOn'],
  ['grey', 'particles', '', 'dustySpot'],
  ['grey', 'none', '', 'webcore'],
  ['grey', 'fire', '', null],
  ['brown', 'none', '', 'punchToBloat'],
  ['violet', 'none', '#ffffff', 'chaseMe'],
  ['violet', 'none', '#123456', 'randomWalk'],
]);

test('the hold opens the show the accent and motion mode name, as in the browser', () => {
  for (const [accent, motion, custom, show] of HELD_CASES)
    assert.equal(withPage(accent, motion, custom, () => heldShow()), show, `${accent} + ${motion} + '${custom}'`);
});

test('stencil.EasterEggs: the page\'s shows, a word lookup, and webcoreMode as a switch', () => {
  withPage('violet', 'particles', '', (skin) => {
    const eggs = createEasterEggs(globalThis.document);
    assert.deepEqual(eggs.what(), PAGE_SHOWS);
    assert.equal(typeof eggs.neonOn, 'function');
    assert.equal('pinkVibe' in eggs, false);
    assert.equal(eggs.webcoreMode, false);
    eggs.webcoreMode = true;
    assert.equal(skin.on, true);
    eggs.webcoreMode = true;
    assert.equal(skin.on, true, 'assigning the state it is in does nothing');
    eggs.webcoreMode = false;
    assert.equal(skin.on, false);
    assert.equal(eggs.of('  NEONON '), eggs, 'a call answers the facade, so calls chain');
  });
});
