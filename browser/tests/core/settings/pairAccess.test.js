// A new pairing guest's access (core/settings/pairAccess.js): Viewer unless Visuals & settings chose Editor,
// stored under its own key, an unknown or unreadable value falling back to pair.json's default, and every
// invite starting at it (rtc/inviteHandle.js reads it as each invite is made).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { newGuestAccess, setNewGuestAccess, reloadNewGuestAccess, onNewGuestAccess, PAIR_ACCESS_KEY } from '../../../js/core/settings/pairAccess.js';
import { inviteHandle } from '../../../js/net/pair/rtc/inviteHandle.js';

const store = new Map();
globalThis.localStorage = { getItem: (k) => store.get(k) ?? null, setItem: (k, v) => store.set(k, String(v)), removeItem: (k) => store.delete(k) };

test('a new guest is a viewer until the setting says editor, and the choice outlives a reload', () => {
  store.clear();
  assert.equal(reloadNewGuestAccess(), 'view');
  assert.equal(setNewGuestAccess('edit'), 'edit');
  assert.equal(store.get(PAIR_ACCESS_KEY), 'edit');
  assert.equal(reloadNewGuestAccess(), 'edit');
  assert.equal(newGuestAccess(), 'edit');
});

test('an unknown word, a junk store or a refused one falls back to viewer', () => {
  assert.equal(setNewGuestAccess('owner'), 'view');
  store.set(PAIR_ACCESS_KEY, '{"junk":1}');
  assert.equal(reloadNewGuestAccess(), 'view');
  const had = globalThis.localStorage;
  globalThis.localStorage = { getItem: () => { throw new Error('blocked'); }, setItem: () => { throw new Error('blocked'); } };
  try { assert.equal(reloadNewGuestAccess(), 'view'); assert.equal(setNewGuestAccess('edit'), 'edit'); } finally { globalThis.localStorage = had; }
});

test('each invite starts at the setting in force as it is made', () => {
  const inv = { code: 'c', secret: 's', accept: async () => ({}), cancel() {} };
  const hooks = { expired: () => false, withdraw() {}, changed() {}, admit() {} };
  setNewGuestAccess('view');
  assert.equal(inviteHandle(inv, hooks).access, 'view');
  setNewGuestAccess('edit');
  assert.equal(inviteHandle(inv, hooks).access, 'edit');
  setNewGuestAccess('view');
});

test('a watcher hears each change once, never a set that changes nothing, and stops when it unsubscribes', () => {
  setNewGuestAccess('view');
  const heard = [];
  const off = onNewGuestAccess((a) => heard.push(a));
  setNewGuestAccess('edit');
  setNewGuestAccess('edit');
  setNewGuestAccess('view');
  off();
  setNewGuestAccess('edit');
  assert.deepEqual(heard, ['edit', 'view']);
  setNewGuestAccess('view');
});

test('another tab\'s choice holds here at once: the setting is read as each invite is made', () => {
  setNewGuestAccess('view');
  store.set(PAIR_ACCESS_KEY, 'edit');   // what another tab's Visuals & settings wrote
  assert.equal(newGuestAccess(), 'edit');
  store.set(PAIR_ACCESS_KEY, 'view');
  assert.equal(newGuestAccess(), 'view');
});

test('where storage refuses the write, this session still honours its own choice', () => {
  const had = globalThis.localStorage;
  globalThis.localStorage = { getItem: () => 'view', setItem: () => { throw new Error('quota'); } };
  try {
    assert.equal(setNewGuestAccess('edit'), 'edit');
    assert.equal(newGuestAccess(), 'edit');
  } finally { globalThis.localStorage = had; reloadNewGuestAccess(); }
});
