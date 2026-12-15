// A skin's module and sheets fetched on its first wear (js/ui/skin/load.js): its sheets linked after the page's
// own in the table's order, once; the wait ends as each loads or fails; one module fetch however often asked.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubDocument, createStubElement } from '../../helpers/dom.js';
import { SKIN_SHEETS, SKIN_NAMES, enableSkinSheets, linkSkinSheets, loadSkin, loadedSkin, loadedSkins } from '../../../js/ui/skin/load.js';

// A document whose links carry `sheet`, as a real one's do, and report what they were given.
const pageWith = (hrefs = []) => {
  const doc = createStubDocument({ createElement: (tag) => createStubElement(tag, { sheet: null }) });
  for (const href of hrefs) {
    const link = createStubElement('link', { sheet: {} });
    link.setAttribute('href', href);
    doc.head.append(link);
  }
  doc.querySelectorAll = (sel) => (sel === 'link[rel="stylesheet"]' ? doc.head.children : []);
  return doc;
};

test('a skin\'s sheets are linked after the page\'s own, in order, and the wait ends once each has loaded or failed', async () => {
  const doc = pageWith(['css/theme.css']);
  let done = false;
  const wait = linkSkinSheets('creed', doc).then(() => { done = true; });
  const added = doc.head.children.slice(1);
  assert.deepEqual(added.map((l) => l.href), SKIN_SHEETS.creed);
  assert.ok(added.every((l) => l.rel === 'stylesheet'));
  for (const l of added.slice(1)) l.onload();
  await new Promise((r) => setImmediate(r));
  assert.equal(done, false, 'one sheet still on its way');
  added[0].onerror();
  await wait;
  assert.equal(done, true);
});

test('a sheet already linked (by the pre-paint script) is not linked again', async () => {
  const doc = pageWith(SKIN_SHEETS.vice.slice(0, 2));
  linkSkinSheets('vice', doc);
  assert.deepEqual(doc.head.children.slice(2).map((l) => l.href), SKIN_SHEETS.vice.slice(2));
  const full = pageWith(SKIN_SHEETS.vice);
  await linkSkinSheets('vice', full);
  assert.equal(full.head.children.length, SKIN_SHEETS.vice.length);
});

test('a document without a style engine links nothing, and an unknown skin has no sheets', async () => {
  const doc = createStubDocument();
  await linkSkinSheets('aqua', doc);
  assert.equal(doc.head.children.length, 0);
  await linkSkinSheets('nosuch', pageWith());
});

test('every skin loads its own session, once, and stays among the loaded', async () => {
  assert.deepEqual(SKIN_NAMES, Object.keys(SKIN_SHEETS), 'one list of skins, in the sheets\' order');
  assert.equal(loadedSkin('aqua'), null);
  const asks = [loadSkin('aqua', createStubDocument()), loadSkin('aqua', createStubDocument())];
  const [a, b] = await Promise.all(asks);
  assert.equal(a, b);
  assert.equal(a.name, 'aqua');
  assert.equal(loadedSkin('aqua'), a);
  assert.ok(loadedSkins().includes(a));
  assert.equal(await loadSkin('nosuch'), null);
});

test('a skin\'s sheets go off with it and on with it, and no other skin\'s or the page\'s own', () => {
  const doc = pageWith(['css/theme.css', ...SKIN_SHEETS.creed, ...SKIN_SHEETS.aqua]);
  const offOf = () => doc.head.children.filter((l) => l.sheet.disabled).map((l) => l.getAttribute('href'));
  enableSkinSheets('creed', false, doc);
  assert.deepEqual(offOf(), SKIN_SHEETS.creed, 'creed\'s, off: its rules cost every style pass while another is worn');
  enableSkinSheets('creed', true, doc);
  assert.deepEqual(offOf(), []);
  const loading = pageWith(SKIN_SHEETS.creed);
  loading.head.children[0].sheet = null;
  enableSkinSheets('creed', false, loading);
  assert.equal(loading.head.children[1].sheet.disabled, true, 'a sheet still loading is passed over, not thrown on');
});
