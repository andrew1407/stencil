// The skins' sheets on the extension's five pages: every page links the same ones in the same order, none in the tree
// is left unlinked, and lib/skin/marks.css hides the stock mark by the very attribute each skin's own code flags a
// redrawn mark with.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readdirSync } from 'node:fs';
import { read } from '../../helpers/skinSheets.js';
import { SKINS } from '../../../src/lib/logo/stageRules.js';

const PAGES = ['src/crop/crop.html', 'src/devtools/panel.html', 'src/options/options.html', 'src/popup/popup.html',
  'src/sidepanel/sidepanel.html'];
const FOLDERS = [...SKINS, 'skin'];
const lib = (rel) => new URL(`../../../src/lib/${rel}`, import.meta.url);

// A page's skin sheets as `<folder>/<file>.css`, in document order: its own links, with every skin's from the
// lib/skin/sheets.js table where its data-skin-sheets tag stands.
const TAG = '<script src="../lib/skin/sheets.js" data-skin-sheets></script>';
const TABLE = [...read('src/lib/skin/sheets.js').matchAll(/(\w+): '([a-z ]+)'/g)]
  .flatMap(([, skin, names]) => names.split(' ').map((n) => `${skin}/${n}.css`));
const skinSheets = (page) => [...read(page).replace(TAG, TABLE.map((h) => `<link rel="stylesheet" href="../lib/${h}">`).join(''))
  .matchAll(/<link rel="stylesheet" href="\.\.\/lib\/([\w-]+\/[\w-]+\.css)">/g)]
  .map(([, href]) => href).filter((href) => FOLDERS.includes(href.split('/')[0]));

test('every page stands the skin-sheets tag in the same place among the same shared sheets', () => {
  const want = skinSheets(PAGES[0]);
  assert.ok(want.length >= FOLDERS.length);
  for (const page of PAGES) {
    assert.equal(read(page).split(TAG).length, 2, `${page} carries the tag once`);
    assert.doesNotMatch(read(page), new RegExp(`href="\\.\\./lib/(${[...SKINS].join('|')})/`), `${page} links no skin's sheet itself`);
    assert.deepEqual(skinSheets(page), want, page);
  }
});

test('every sheet a skin keeps is linked, by the table or by every page', () => {
  const linked = new Set(skinSheets(PAGES[0]));
  for (const folder of FOLDERS)
    for (const file of readdirSync(lib(`${folder}/`)).filter((f) => f.endsWith('.css')))
      assert.ok(linked.has(`${folder}/${file}`), `${folder}/${file}`);
  for (const sheet of TABLE) assert.ok(FOLDERS.includes(sheet.split('/')[0]) && sheet.split('/')[0] !== 'skin', sheet);
});

test('the stock mark hides under each skin by the attribute that skin flags its own mark with', () => {
  const marks = read('src/lib/skin/marks.css');
  for (const skin of SKINS) {
    const flag = new RegExp(`:root\\[data-skin="${skin}"\\] \\.logo:not\\(\\[(data-[a-z]+)\\]\\)`).exec(marks)?.[1];
    assert.ok(flag, `${skin} has its rule`);
    const sources = readdirSync(lib(`${skin}/`)).filter((f) => f.endsWith('.js')).map((f) => read(`src/lib/${skin}/${f}`));
    assert.ok(sources.some((js) => js.includes(`'${flag}'`)), `${skin} flags a mark with ${flag}`);
  }
});
