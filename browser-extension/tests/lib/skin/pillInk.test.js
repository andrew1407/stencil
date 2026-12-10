// An unticked toggle pill (.chk) keeps its words readable under every session skin: lib/theme/controls.css inks it
// in --accent-2 on the dark face with a selector a skin's tile rule does not outrank, so each skin re-inks it itself.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const SKINS = ['webcore', 'aqua', 'retrowave', 'vice', 'destiny', 'creed', 'playstencil', 'feelstencil'];
const chrome = (skin) => readFileSync(new URL(`../../../src/lib/${skin}/chrome.css`, import.meta.url), 'utf8');

test('the base sheet still inks an unticked pill on the dark face', () => {
  const base = readFileSync(new URL('../../../src/lib/theme/controls.css', import.meta.url), 'utf8');
  assert.match(base, /:root\[data-theme="dark"\] \.chk:not\(:has\(> input:checked\)\) \{\s*color: var\(--accent-2\)/);
});

test('every skin re-inks an unticked pill in its own tile ink', () => {
  for (const skin of SKINS) {
    const rule = new RegExp(`:root\\[data-skin="${skin}"\\] \\.chk:not\\(:has\\(> input:checked\\)\\) \\{ color: [^;]+; \\}`);
    assert.match(chrome(skin), rule, skin);
  }
});
