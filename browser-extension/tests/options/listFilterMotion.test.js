// options/pins.js and connections.js loaded in the options-page rig with motion on: a filter change
// plays the rows it excludes out where they stood and the rows it re-admits in, a delete scatters and
// leaves its list (so the rebuild never fades it as a filtered row), and an added connection arrives
// by its materialize alone. The transition's own mechanics: motion.test.js.
import { test, before, after, mock } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../helpers/popupRig.js';
import { mockFetch } from '../helpers/serverMock.js';
import { PINS_KEY } from '../../src/lib/prefs/pins.js';
import { LEAVE_MS, DISINTEGRATE_MS } from '../../src/lib/motion.js';

const CONNS_KEY = 'stencil-connections';
const pin = (source, site) => ({ source, site, resource: `${site}/page`, name: 'n', kind: 'image', t: 1 });
const PINS = [pin('https://cdn.example/a.png', 'https://a.example'), pin('https://cdn.example/b.png', 'https://b.example')];
const CONNS = [
  { url: 'https://admin.example', token: 'a', credentialKind: 'admin' },
  { url: 'https://plain.example', token: 'b', credentialKind: '' },
];
let rig, pinList, connList;
const savedFetch = globalThis.fetch;
const radios = ['all', 'admin', 'other'].map((value) => ({ value, checked: value === 'all', listeners: [], addEventListener(t, fn) { this.listeners.push(fn); } }));
const settle = async () => { for (let i = 0; i < 12; i++) await new Promise((r) => setImmediate(r)); };
// The page's timers run on a hand-wound clock, so "after the leave" is a fact and not a sleep.
const advance = async (ms) => { mock.timers.tick(ms); await settle(); };
const pickKind = async (value) => { for (const r of radios) r.checked = r.value === value; radios[0].listeners[0](); await settle(); };
const pickSite = async (site) => { rig.byId('pin-site').value = site; rig.byId('pin-site').fire('change', {}); await settle(); };
// Each row of `list` as [the host it names, the motion classes it wears].
const shown = (list, attr) => list.children.map((li) => [new URL(li.dataset[attr].split('\n')[0]).host,
  ['filter-in', 'filter-out', 'leaving', 'materializing'].filter((c) => li.classes.has(c)).join(' ')]);

before(async () => {
  mock.timers.enable({ apis: ['setTimeout'] });   // before the modules load: a list hold keeps the timer it was made with
  rig = installPopupRig({ page: 'src/options/options.html', local: { [PINS_KEY]: PINS, [CONNS_KEY]: CONNS } });
  const server = mockFetch();
  globalThis.fetch = async (url, init) => (new URL(url).host === 'new.example' ? server(url, init) : new Response('{}', { status: 401 }));
  globalThis.CSS = { escape: (s) => s };
  Object.assign(rig.byId('conn-filters'), {
    querySelector: (sel) => radios.find((r) => (sel === 'input:checked' ? r.checked : sel.includes(`"${r.value}"`))),
    querySelectorAll: () => radios,
  });
  rig.byId('pin-show-server').closest = () => ({});   // its .chk wrapper, which the pin list hides
  rig.byId('pin-site').value = 'all';
  // A row leaves and re-enters its list as a page's does: the stub's own remove only flags the element.
  const make = rig.doc.createElement;
  rig.doc.createElement = (tag) => {
    const el = make(tag);
    el.remove = () => { if (el.parent) el.parent.children = el.parent.children.filter((c) => c !== el); el.parent = null; };
    if (tag === 'li') el.rect = { left: 0, top: 0, right: 300, bottom: 40, width: 300, height: 40 };   // a row big enough to scatter
    return el;
  };
  [pinList, connList] = ['pin-list', 'conn-list'].map((id) => Object.assign(rig.byId(id), {
    insertBefore(el, ref) { const at = this.children.indexOf(ref); el.parent = this; this.children.splice(at < 0 ? this.children.length : at, 0, el); },
    querySelector(sel) { return this.children.find((li) => sel.includes(`"${li.dataset.url}"`)) ?? null; },
  }));
  await import('../../src/options/connections.js');
  await settle();
});
after(() => { mock.timers.reset(); globalThis.fetch = savedFetch; delete globalThis.CSS; rig.restore(); });

test('the pin list: a site pick plays the other site\'s row out where it stood, and All plays it back in', async () => {
  await pickSite('https://b.example');
  assert.deepEqual(shown(pinList, 'key'), [['a.example', 'filter-out'], ['b.example', '']]);
  await pickSite('all');
  assert.deepEqual(shown(pinList, 'key'), [['a.example', 'filter-in'], ['b.example', '']], 'the ghost is gone under the row that came back');
});

test('the connection list, keyed by address: a kind pick plays the other kind out, and All plays it back in', async () => {
  await pickKind('admin');
  assert.deepEqual(shown(connList, 'url'), [['admin.example', ''], ['plain.example', 'filter-out']]);
  await pickKind('all');
  assert.deepEqual(shown(connList, 'url'), [['admin.example', ''], ['plain.example', 'filter-in']]);
});

test('a delete leaves on its own heavier effect and is out of the list before the rebuild, never a filtered ghost', async () => {
  const [unpinned] = pinList.children, [, removed] = connList.children;
  unpinned.children[2].children[1].fire('click', {});
  removed.children[1].children[1].fire('click', {});
  await settle();
  for (const li of [unpinned, removed]) {
    assert.ok(li.classes.has('leaving') && li.parent, 'still in its list, leaving');
    assert.ok(li.__dustHost?.__cloud.motes.length > 0, 'in a cloud of its own motes');
  }
  await advance(LEAVE_MS);
  assert.deepEqual(shown(pinList, 'key').map(([host]) => host), ['b.example'], 'the pin left the list and the rebuild followed');
  assert.deepEqual(rig.chrome.peek()[CONNS_KEY].map((c) => c.url), ['https://admin.example']);
  assert.deepEqual(connList.children.map((li) => li.dataset.url), ['https://admin.example'], 'the row is out before its list is rebuilt');
  const held = connList.children[0];
  await advance(DISINTEGRATE_MS);
  assert.notEqual(connList.children[0], held, 'the rebuild waited for the scatter to settle');
  assert.deepEqual(shown(connList, 'url'), [['admin.example', '']]);
  for (const li of [unpinned, removed]) assert.ok(!li.classes.has('filter-out'), 'a deleted row is never faded as a filtered one');
});

test('an added connection arrives by its materialize alone, never ramped in by the filter too', async () => {
  rig.byId('conn-url').value = 'https://new.example';
  rig.byId('conn-add').fire('click', {});
  await settle();
  assert.equal(rig.byId('conn-status').textContent.includes('Failed'), false, rig.byId('conn-status').textContent);
  assert.deepEqual(shown(connList, 'url'), [['new.example', 'materializing'], ['admin.example', '']]);
  await advance(DISINTEGRATE_MS);
  assert.deepEqual(shown(connList, 'url'), [['new.example', ''], ['admin.example', '']], 'and stands once its hold settles');
});
