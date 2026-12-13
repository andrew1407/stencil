// The boot sweep and the refresh-on-open snap (js/core/storage/session.js): expired projects go at
// boot and a store that throws only warns; opening a project that refreshes pushes its expiry out
// by its own period, while keep-forever and a switched-off refresh are left alone.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { restoreProjects, autoRefreshOnOpen } from '../../../js/core/storage/session.js';
import { ProjectsStore, PROJECT_PREFIX, addPeriod } from '../../../js/core/project/store/projectsStore.js';
import { createMemoryStorage } from '../../helpers/memoryStorage.js';

const NOW = 1_700_000_000_000;
const rig = (rows) => {
  const kv = createMemoryStorage();
  const store = new ProjectsStore(kv);
  for (const row of rows) store.upsert({ name: row.id, updatedAt: 1, ...row }, { image: null, layout: {} });
  const storage = { store, broadcasts: 0, scheduleSyncBroadcast() { this.broadcasts++; } };
  return { kv, store, storage };
};

test('boot removes every project past its expiry — row and payload — and keeps the rest', (t) => {
  t.mock.timers.enable({ apis: ['Date'], now: NOW });
  const { kv, store, storage } = rig([
    { id: 'old', expiresAt: NOW - 1 }, { id: 'due-later', expiresAt: NOW + 1 }, { id: 'forever', expiresAt: 0 },
  ]);
  restoreProjects(storage);
  assert.deepEqual(store.list().map((m) => m.id).sort(), ['due-later', 'forever']);
  assert.equal(kv.getItem(PROJECT_PREFIX + 'old'), null);
  assert.notEqual(kv.getItem(PROJECT_PREFIX + 'forever'), null);
});

test('a store that throws at boot is a warning, never a failed start', (t) => {
  const warned = t.mock.method(console, 'warn', () => {});
  const storage = { store: { migrateLegacy() { throw new Error('blocked'); }, sweepExpired() { throw new Error('never reached'); } } };
  assert.doesNotThrow(() => restoreProjects(storage));
  assert.equal(warned.mock.callCount(), 1);
});

test('opening a refreshing project snaps its expiry to now + its own period', (t) => {
  t.mock.timers.enable({ apis: ['Date'], now: NOW });
  const { store, storage } = rig([
    { id: 'weekly', expiresAt: NOW + 5, autoRefresh: true, refreshPeriod: 'week' },
    { id: 'monthly', expiresAt: NOW + 5, autoRefresh: true, refreshPeriod: 'month' },
    { id: 'odd', expiresAt: NOW + 5, autoRefresh: true, refreshPeriod: 'aeon' },
  ]);
  for (const id of ['weekly', 'monthly', 'odd']) autoRefreshOnOpen(storage, id);
  assert.equal(store.getMeta('weekly').expiresAt, addPeriod(NOW, 'week'));
  assert.equal(store.getMeta('monthly').expiresAt, addPeriod(NOW, 'month'));
  assert.equal(store.getMeta('odd').expiresAt, addPeriod(NOW, 'week'), 'an unknown period counts as a week');
  assert.equal(storage.broadcasts, 3, 'each snap is told to the other tabs');
});

test('keep-forever, a switched-off refresh and an unknown id are left alone and tell no tab', (t) => {
  t.mock.timers.enable({ apis: ['Date'], now: NOW });
  const { store, storage } = rig([
    { id: 'forever', expiresAt: 0, autoRefresh: true },
    { id: 'fixed', expiresAt: NOW + 5, autoRefresh: false },
  ]);
  for (const id of ['forever', 'fixed', 'ghost']) autoRefreshOnOpen(storage, id);
  assert.deepEqual([store.getMeta('forever').expiresAt, store.getMeta('fixed').expiresAt], [0, NOW + 5]);
  assert.equal(storage.broadcasts, 0);
});
