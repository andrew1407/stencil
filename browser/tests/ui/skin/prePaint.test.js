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

test('the pre-paint sheets are each skin\'s sheets of the modules\' table, in the same order', () => {
  const src = readFileSync(new URL('prePaintTheme.js', js), 'utf8');
  const table = JSON.parse(readFileSync(new URL('config/skinSheets.json', js), 'utf8'));
  const inline = Object.fromEntries([...src.match(/const SKIN_SHEETS = \{([^}]*)\}/)[1].matchAll(/(\w+): '([^']*)'/g)]
    .map(([, skin, names]) => [skin, names.split(' ').map((n) => `css/${skin}/${n}.css`)]));
  assert.deepEqual(inline, table);
});

test('index.html links no skin sheet itself: the pre-paint tag, after its last stylesheet, links the stored one', () => {
  const html = readFileSync(new URL('../index.html', js), 'utf8');
  const table = JSON.parse(readFileSync(new URL('config/skinSheets.json', js), 'utf8'));
  for (const href of Object.values(table).flat()) assert.ok(!html.includes(`href="${href}"`), href);
  const tag = html.indexOf('<script src="js/prePaintTheme.js" data-skin-sheets></script>');
  assert.ok(tag > 0 && tag > html.lastIndexOf('rel="stylesheet"'), 'the skin sheets land after every sheet of the page');
  const launch = readFileSync(new URL('../launch.html', js), 'utf8');
  assert.match(launch, /<script src="js\/prePaintTheme\.js"><\/script>/, 'a page without the skins links none');
});

test('every sheet under a skin\'s css folder is in the table, so none ships unlinked', () => {
  const table = JSON.parse(readFileSync(new URL('config/skinSheets.json', js), 'utf8'));
  for (const [skin, sheets] of Object.entries(table)) {
    const files = readdirSync(new URL(`../css/${skin}/`, js)).map((f) => `css/${skin}/${f}`);
    assert.deepEqual([...sheets].sort(), files.sort(), skin);
  }
});

test('the pre-paint tiled skins are the ones whose session declares `tiles`', () => {
  const tiled = readdirSync(new URL('ui/', js)).filter((dir) => {
    const toggle = new URL(`ui/${dir}/toggle.js`, js);
    return existsSync(toggle) && /^\s*tiles: true,/m.test(readFileSync(toggle, 'utf8'));
  });
  assert.deepEqual(inlined('TILED_SKINS').sort(), tiled.sort());
});
