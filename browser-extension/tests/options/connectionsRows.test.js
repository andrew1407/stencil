// options/connections.js loaded in the options-page rig: the rows it renders for saved servers —
// the admin cue and its badge beside the actions, the trash-glyph remove, the kind filter and
// the reachability dot.
import { test, before, after } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../helpers/popupRig.js';
import { icon } from '../../src/lib/icons.js';

const CONNS = [
  { url: 'https://admin.example', token: 'a', credentialKind: 'admin' },
  { url: 'https://plain.example', token: 'b', credentialKind: '' },
];
let rig;
let kind = 'all';
const savedFetch = globalThis.fetch;
const settle = async () => { for (let i = 0; i < 8; i++) await new Promise((r) => setImmediate(r)); };
const rows = () => rig.byId('conn-list').children.filter((li) => !li.removed);
const radios = ['all', 'admin', 'other'].map((value) => ({ value, listeners: [], addEventListener(t, fn) { this.listeners.push(fn); } }));

before(async () => {
  rig = installPopupRig({ page: 'src/options/options.html', local: { 'stencil-connections': CONNS } });
  globalThis.fetch = async () => new Response('{}', { status: 401 });
  Object.assign(rig.byId('conn-filters'), {
    querySelector: (sel) => (sel === 'input:checked' ? { value: kind } : null),
    querySelectorAll: (sel) => (sel === 'input' ? radios : []),
  });
  rig.byId('pin-show-server').closest = () => ({});   // its .chk wrapper, which the pin list hides
  await import('../../src/options/connections.js');
  await settle();
});
after(() => { globalThis.fetch = savedFetch; rig.restore(); });

test('an admin connection wears the gold cue and explains what admin means', () => {
  const [admin, plain] = rows();
  assert.deepEqual(['pin-row', 'conn-row', 'conn-admin'].map((c) => admin.classList.contains(c)), [true, true, true]);
  assert.equal(admin.getAttribute('data-title'), 'Admin connection — its credential can mint session tokens');
  assert.deepEqual(['pin-row', 'conn-row', 'conn-admin'].map((c) => plain.classList.contains(c)), [true, true, false]);
  assert.equal(admin.dataset.url, 'https://admin.example');
});

test('the admin badge sits between the row\'s info and its actions, never inside the name', () => {
  const [admin, plain] = rows();
  const [info, badge, actions] = admin.children;
  assert.equal(info.className, 'pin-info');
  assert.equal(badge.className, 'pin-badge-server conn-badge-admin');
  assert.equal(badge.textContent, 'admin');
  assert.match(badge.getAttribute('data-title'), /^Admin credential/);
  assert.equal(actions.className, 'pin-actions');
  assert.equal(info.children[0].children.some((c) => c.className?.includes('conn-badge-admin')), false);
  assert.deepEqual(plain.children.map((c) => c.className), ['pin-info', 'pin-actions']);
});

test('removing a connection is the danger-coloured trash glyph, labelled as forgetting its token', () => {
  const [, remove] = rows()[0].children[2].children;
  assert.equal(remove.className, 'pin-btn danger');
  assert.equal(remove.innerHTML, icon('trash', { size: 15 }));
  assert.equal(remove.getAttribute('data-title'), 'Remove connection — forgets its saved token');
});

test('the kind filter re-renders to the chosen kind', async () => {
  kind = 'admin';
  for (const r of radios) for (const fn of r.listeners) fn();
  await settle();
  assert.deepEqual(rows().map((li) => li.dataset.url), ['https://admin.example']);
  kind = 'other';
  for (const fn of radios[0].listeners) fn();
  await settle();
  assert.deepEqual(rows().map((li) => li.dataset.url), ['https://plain.example']);
  kind = 'all';
  for (const fn of radios[0].listeners) fn();
  await settle();
  assert.equal(rows().length, 2);
});

test('a server that does not answer shows the error dot', () => {
  const dot = rows()[0].children[0].children[0].children[0];
  assert.equal(dot.className, 'conn-status conn-status-error');
  assert.equal(dot.getAttribute('data-title'), 'Not reachable');
});
