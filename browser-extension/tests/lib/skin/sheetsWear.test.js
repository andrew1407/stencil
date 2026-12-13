// lib/skin/sheets.js on a page (a classic script, run in a fabricated page): the stored skin's sheets linked before
// its tag render-blocking with its painters preloaded, any other skin's linked once on its first wear, the wait over
// as each loads or fails; and the StencilSkin stamp (lib/prefs/shellPrefs.js) held until that wear is in.
import test from 'node:test';
import assert from 'node:assert/strict';
import vm from 'node:vm';
import { read } from '../../helpers/skinSheets.js';
import { loadAccent } from '../../helpers/accentSandbox.js';

const SRC = read('src/lib/skin/sheets.js');

// Runs the script with its tag in a head; `tagged` false is a page without the skins.
const page = ({ stored = null, tagged = true } = {}) => {
  const head = [];
  const el = (tag) => ({ tagName: tag.toUpperCase(), attrs: {}, setAttribute(k, v) { this.attrs[k] = v; } });
  const anchor = { src: 'chrome-extension://x/src/lib/skin/sheets.js', hasAttribute: (k) => tagged && k === 'data-skin-sheets',
    before: (node) => head.splice(head.indexOf(anchor), 0, node) };
  head.push(anchor);
  const window = {};
  const document = { currentScript: anchor, createElement: el,
    documentElement: { getAttribute: (k) => (k === 'data-skin' ? stored : null) } };
  vm.runInNewContext(SRC, { window, document, URL, Promise, Object });
  return { head, anchor, facade: window.StencilSkinSheets, links: () => head.filter((n) => n.rel === 'stylesheet') };
};
const flush = () => new Promise((r) => setImmediate(r));

test('the stored skin\'s sheets go in before the tag, render-blocking, its painters preloaded', () => {
  const { head, anchor, links } = page({ stored: 'creed' });
  assert.deepEqual(links().map((l) => l.href.split('/lib/')[1]),
    ['creed/tokens.css', 'creed/ground.css', 'creed/chrome.css', 'creed/windows.css', 'creed/chat.css']);
  assert.ok(links().every((l) => l.attrs.blocking === 'render'));
  assert.equal(head.at(-1), anchor, 'all of it where the tag stands');
  assert.deepEqual(head.filter((n) => n.rel === 'modulepreload').map((l) => l.href), ['chrome-extension://x/src/lib/creed/skin.js']);
});

test('a page without the tag\'s flag, or with no skin stored, links nothing', () => {
  assert.equal(page({ stored: 'creed', tagged: false }).head.length, 1);
  assert.equal(page({ tagged: false }).facade, undefined);
  assert.equal(page().head.length, 1);
});

test('a skin is linked once on its first wear and ready once every sheet and its painters are in', async () => {
  const { facade, links } = page();
  const asked = [];
  facade.prepare = (name) => { asked.push(name); return Promise.resolve(); };
  const wear = facade.wear('vice');
  assert.equal(facade.wear('vice'), wear, 'one fetch');
  assert.equal(links().length, 4);
  assert.ok(links().every((l) => !l.attrs.blocking), 'a later wear blocks no paint');
  links().slice(0, 3).forEach((l) => l.onload());
  await flush();
  assert.equal(facade.ready('vice'), false, 'one sheet still on its way');
  links()[3].onerror();
  await wear;
  assert.equal(facade.ready('vice'), true);
  assert.deepEqual(asked, ['vice']);
  await facade.wear('nosuch');
});

test('the stamp waits for the wear, and a later switch outruns an earlier one still waiting', async () => {
  const p = loadAccent();
  const waits = {};
  p.window.StencilSkinSheets = { ready: (n) => n === 'aqua', wear: (n) => new Promise((r) => { waits[n] = r; }) };
  p.skin.creed.set(true);
  assert.equal(p.dataSkin(), null, 'not before its sheets');
  waits.creed();
  await flush();
  assert.equal(p.dataSkin(), 'creed');
  p.skin.vice.set(true);
  p.skin.aqua.set(true);
  assert.equal(p.dataSkin(), 'aqua', 'a skin already in is stamped at once');
  waits.vice();
  await flush();
  assert.equal(p.dataSkin(), 'aqua', 'the earlier switch never lands');
});
