// The per-skin tables a new skin joins: lib/skin/registry.js, the painters of lib/skin/install.js, the sheets of
// lib/skin/sheets.js and the pre-paint LOOK of lib/prefs/shellPrefs.js (classic scripts, read as text) name the skins of stageRules.js.
import test from 'node:test';
import assert from 'node:assert/strict';
import { read } from '../../helpers/skinSheets.js';
import { SKINS } from '../../../src/lib/logo/stageRules.js';
import { SESSION_SKINS } from '../../../src/lib/skin/registry.js';
import { hasSkinSwitch, toggleSkin } from '../../../src/lib/skin/switch.js';

const names = [...SKINS].sort();
const keys = (src, re) => [...src.matchAll(re)].map(([, name]) => name).sort();

test('the registry, the painters and the pre-paint look name the same skins', () => {
  assert.deepEqual(Object.keys(SESSION_SKINS).sort(), names);
  assert.deepEqual(keys(read('src/lib/skin/install.js'), /(\w+): \(\) => import\('\.\.\/\1\/skin\.js'\)/g), names, 'install.js MAKERS');
  assert.deepEqual(keys(read('src/lib/skin/sheets.js'), /(\w+): '[a-z ]+'/g), names, 'sheets.js SHEETS');
  assert.deepEqual(keys(read('src/lib/prefs/shellPrefs.js'), /(\w+): \{ motion: '/g), names, 'shellPrefs.js LOOK');
});

test('a skin flips through its own switch on the facade: webcore the facade itself, the others its member', () => {
  const sw = () => { let on = false; return { get: () => on, set: (v) => (on = v) }; };
  const facade = { ...sw(), ...Object.fromEntries(names.filter((n) => n !== 'webcore').map((n) => [n, sw()])) };
  for (const name of names) {
    assert.ok(hasSkinSwitch(name), name);
    assert.equal(toggleSkin(name, { StencilSkin: facade }), true, `${name} on`);
    assert.equal((name === 'webcore' ? facade : facade[name]).get(), true, `${name} flipped its own switch`);
    assert.equal(toggleSkin(name, { StencilSkin: facade }), false, `${name} off`);
  }
  assert.equal(hasSkinSwitch('name'), false, 'a facade member that is no skin');
  assert.equal(toggleSkin('creed', {}), false, 'no facade');
});
