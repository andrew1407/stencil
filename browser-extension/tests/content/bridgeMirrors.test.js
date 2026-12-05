// The classic content scripts cannot import, so each carries hand copies of a few constants.
// Each copy is pinned here to the value its original holds.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { PINS_KEY } from '../../src/lib/prefs/pins.js';
import { LEDGER_KEY } from '../../src/lib/prefs/ledger.js';
import { ACCENT_HEX, ACCENT_STORAGE_KEY } from '../../src/lib/highlight/color.js';
import { DEFAULT_EDITOR_URL } from '../../src/lib/prefs/settings.js';
import { REGISTRY_KEY } from '../../../browser/js/core/project/store/projectsStore.js';

const read = (rel) => readFileSync(new URL(rel, import.meta.url), 'utf8');
const constOf = (src, name) => {
  const m = new RegExp(`const ${name} = '([^']*)'`).exec(src);
  assert.ok(m, `${name} is no longer a string constant`);
  return m[1];
};

test('the page-API bridge\'s storage keys and accent table are the originals\'', () => {
  const src = read('../../src/content/pageApiBridge.js');
  assert.equal(constOf(src, 'FILTERS_KEY'), constOf(read('../../src/lib/highlight/filterUi.js'), 'FILTERS_KEY'));
  assert.equal(constOf(src, 'PINS_KEY'), PINS_KEY);
  assert.equal(constOf(src, 'LEDGER_KEY'), LEDGER_KEY);
  assert.equal(constOf(src, 'ACCENT_KEY'), ACCENT_STORAGE_KEY);
  const line = /const ACCENT_HEX = \{([^}]*)\}/.exec(src);
  assert.ok(line, 'ACCENT_HEX is no longer one object literal');
  const copy = Object.fromEntries([...line[1].matchAll(/(\w+): '(#[0-9a-fA-F]{6})'/g)].map((m) => [m[1], m[2]]));
  assert.deepEqual(copy, { ...ACCENT_HEX });
});

test('the editor bridge\'s registry key and default editor URL are the originals\'', () => {
  const src = read('../../src/content/editorBridge.js');
  assert.equal(constOf(src, 'REGISTRY_KEY'), REGISTRY_KEY);
  assert.equal(constOf(src, 'DEFAULT_EDITOR_URL'), DEFAULT_EDITOR_URL);
});
