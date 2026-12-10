// prePaintTheme.js stamps the stored skin before first paint (user report: the Blank image card eased in from the
// default face); as a classic script it inlines the skin names, the still ones and the stored key, held here to the
// modules'.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync, readdirSync, existsSync } from 'node:fs';
import { SKINS } from '../../../js/ui/logo/stageRules.js';
import { SKIN_STORAGE_KEY } from '../../../js/ui/skin/stored.js';

const js = new URL('../../../js/', import.meta.url);
const inlined = (name) => readFileSync(new URL('prePaintTheme.js', js), 'utf8')
  .match(new RegExp(`${name} = \\[([^\\]]*)\\]`))[1].split(',').map((s) => s.trim().replace(/^'|'$/g, '')).filter(Boolean);

test('the pre-paint skin names are the skins', () => {
  assert.deepEqual(inlined('SKIN_NAMES').sort(), [...SKINS].sort());
});

test('the pre-paint still skins are the ones whose session declares `still`', () => {
  const still = readdirSync(new URL('ui/', js)).filter((dir) => {
    const toggle = new URL(`ui/${dir}/toggle.js`, js);
    return existsSync(toggle) && /^\s*still: true,/m.test(readFileSync(toggle, 'utf8'));
  });
  assert.deepEqual(inlined('STILL_SKINS').sort(), still.sort());
});

test('the pre-paint script reads the skin under the key the session stores it by', () => {
  const read = readFileSync(new URL('prePaintTheme.js', js), 'utf8').match(/const skin = localStorage\.getItem\('([^']+)'\)/);
  assert.equal(read?.[1], SKIN_STORAGE_KEY);
});
