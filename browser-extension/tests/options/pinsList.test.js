// options/pins.js and pinRow.js loaded in the options-page rig: what the pin list does with a
// stored pin a page wrote — the site menu's markup, the one button that opens a source, unpin,
// and the confirmed Clear for one site and for all.
import { test, before, after } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../helpers/popupRig.js';
import { PINS_KEY } from '../../src/lib/prefs/pins.js';

const HOSTILE_SITE = 'https://evil.example"><img src=x onerror=alert(1)>';
const pin = (source, site, name = 'n') => ({ source, site, resource: `${site}/page`, name, kind: 'image', t: 1 });
const PINS = [
  pin('https://cdn.example/a.png', 'https://a.example', 'a.png'),
  pin('data:image/png;base64,AAAA', 'https://a.example', 'inline'),
  pin('javascript:alert(1)', HOSTILE_SITE, '<b>bold</b>'),
  pin('chrome://settings/', 'https://b.example'),
  pin('file:///etc/passwd', 'https://b.example'),
  pin('chrome-extension://stencil-ext/src/options/options.html', 'https://b.example'),
  pin('data:text/html,<script>alert(1)</script>', 'https://b.example'),
];
let rig, renderPins;
const opened = [];
const settle = async () => { for (let i = 0; i < 12; i++) await new Promise((r) => setTimeout(r, 0)); };
const rows = () => rig.byId('pin-list').children.filter((li) => !li.removed);
const stored = () => (rig.chrome.peek()[PINS_KEY] || []).map((p) => p.source);
const answer = async (id) => { await settle(); rig.byId(id).fire('click', {}); await settle(); };

before(async () => {
  rig = installPopupRig({ page: 'src/options/options.html', local: { [PINS_KEY]: PINS } });
  globalThis.chrome.tabs.create = async (o) => { opened.push(o.url); return { id: 1 }; };
  // Reduced motion: a row leaves at once, so no assertion waits on a flight.
  globalThis.matchMedia = (q) => ({ matches: /reduce/.test(q), addEventListener() {}, removeEventListener() {} });
  rig.byId('pin-show-server').closest = () => ({});
  rig.byId('pin-site').value = 'all';
  ({ renderPins } = await import('../../src/options/pins.js'));
  await renderPins();
});
after(() => rig.restore());

test('a hostile site and name reach the page as text, never as markup', () => {
  const menu = rig.byId('pin-site').innerHTML;
  assert.ok(!menu.includes('<img'), menu);
  assert.match(menu, /value="https:\/\/evil\.example&quot;&gt;&lt;img src=x onerror=alert\(1\)&gt;"/);
  const hostile = rows()[2];
  const [name] = hostile.children[1].children;
  assert.equal(name.textContent, '<b>bold</b>');
  assert.equal(name.innerHTML, '', 'a name is never parsed');
});

test('Open in new tab opens a web address or an inline picture, and no other scheme', () => {
  for (const li of rows()) li.children[2].children[0].fire('click', {});
  assert.deepEqual(opened, ['https://cdn.example/a.png', 'data:image/png;base64,AAAA']);
});

test('Unpin removes that pin from storage and leaves the rest', async () => {
  rows()[0].children[2].children[1].fire('click', {});
  await settle();
  assert.deepEqual(stored(), PINS.slice(1).map((p) => p.source));
});

test('Clear asks first: No keeps everything, Yes clears the chosen site alone, then all', async () => {
  const site = rig.byId('pin-site'), clear = rig.byId('pin-clear');
  site.value = 'https://b.example';
  clear.fire('click', {});
  await answer('confirm-no');
  assert.equal(stored().length, PINS.length - 1);

  clear.fire('click', {});
  await answer('confirm-yes');
  assert.deepEqual(stored(), ['data:image/png;base64,AAAA', 'javascript:alert(1)']);

  site.value = 'all';
  clear.fire('click', {});
  await answer('confirm-yes');
  assert.deepEqual(stored(), []);
});
