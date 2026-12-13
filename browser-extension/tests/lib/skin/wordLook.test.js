// A skin's word takes a look — a motion, an accent and a face — and holds the user's own three
// until it is taken off. One row per skin: its rules, and a stored look that differs on all three.
import test from 'node:test';
import assert from 'node:assert/strict';
import { loadAccent } from '../../helpers/accentSandbox.js';
import { CREED } from '../../../src/lib/creed/rules.js';
import { DESTINY } from '../../../src/lib/destiny/rules.js';
import { VICE } from '../../../src/lib/vice/rules.js';
import { FEELSTENCIL } from '../../../src/lib/feelstencil/rules.js';
import { PLAYSTENCIL } from '../../../src/lib/playstencil/rules.js';
import { RETROWAVE } from '../../../src/lib/retrowave/rules.js';

const SKINS = [
  ['creed', CREED, { motion: 'fire', accent: 'grass', theme: 'dark' }],
  ['destiny', DESTINY, { motion: 'water', accent: 'grass', theme: 'light' }],
  ['vice', VICE, { motion: 'water', accent: 'grass', theme: 'light' }],
  ['feelstencil', FEELSTENCIL, { motion: 'fire', accent: 'crimson', theme: 'dark' }],
  ['playstencil', PLAYSTENCIL, { motion: 'fire', accent: 'grass', theme: 'dark' }],
  ['retrowave', RETROWAVE, { motion: 'water', accent: 'grass', theme: 'light' }],
];

for (const [name, { look }, own] of SKINS) {
  test(`${name}: the word stores ${look.motion.mode}, ${look.accent} and ${look.theme} as the user's own; off gives back all three`, () => {
    for (const key of ['accent', 'theme']) assert.notEqual(own[key], look[key], `the stored ${key} must differ from the skin's`);
    assert.notEqual(own.motion, look.motion.mode);
    const page = loadAccent({ stored: { stencil_motion: own.motion, stencil_accent: own.accent, stencil_theme: own.theme } });
    assert.equal(page.skin[name].set(true), true);
    assert.equal(page.dataSkin(), name);
    assert.equal(page.store.get('stencil_motion'), look.motion.mode);
    assert.equal(page.store.get('stencil_accent'), look.accent);
    assert.equal(page.dataTheme(), look.theme);
    page.skin[name].set(false);
    assert.equal(page.dataSkin(), null);
    assert.equal(page.motion.get(), own.motion);
    assert.equal(page.store.get('stencil_accent'), own.accent);
    assert.equal(page.theme.get(), own.theme);
    assert.equal(page.dataTheme(), own.theme);
  });
}
