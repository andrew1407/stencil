// "Sync changes to server" off (js/core/remote/syncPref.js): an edit to a fetched server project
// stays in memory — no layout push, no result upload, no field write, no pull and no local save —
// while a deleted project still detaches the editor.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { toasts, RECORD, settle, rig } from '../../helpers/coEditRig.js';
import { createMemoryStorage } from '../../helpers/memoryStorage.js';
import { getSyncToServer, setSyncToServer } from '../../../js/core/remote/syncPref.js';
import { pushLayout, putResult, captureResult } from '../../../js/core/remote/push.js';
import { saveBlockedReason } from '../../../js/core/storage/save.js';
import { pushProjectFieldToServer } from '../../../js/core/project/meta/projectMetaOps.js';

const SYNC_KEY = 'drawingApp_syncToServer';
const line = (x) => ({ points: [{ x, y: 0 }, { x, y: 1 }], color: '#ff0000' });
const hooks = () => ({ saved() {}, toast() {}, reload() {}, adoptServerFilter() {}, live: () => true });

// Each case starts from a fresh store, and leaves the toggle as the next file-level case expects.
const withStore = (t, init = {}) => {
  const store = createMemoryStorage(init);
  globalThis.localStorage = store;
  t.after(() => { globalThis.localStorage = createMemoryStorage(); });
  return store;
};

test('the toggle defaults on, stores 0 / 1, and a store that throws reads as on', (t) => {
  const store = withStore(t);
  assert.equal(getSyncToServer(), true, 'nothing stored is on');
  setSyncToServer(false);
  assert.equal(store.getItem(SYNC_KEY), '0');
  assert.equal(getSyncToServer(), false);
  setSyncToServer(true);
  assert.equal(store.getItem(SYNC_KEY), '1');
  assert.equal(getSyncToServer(), true);
  store.setItem(SYNC_KEY, 'off');
  assert.equal(getSyncToServer(), true, 'only the stored 0 turns it off');
  globalThis.localStorage = { getItem() { throw new Error('denied'); }, setItem() { throw new Error('denied'); } };
  assert.equal(getSyncToServer(), true);
  assert.doesNotThrow(() => setSyncToServer(false));
});

test('sync off: an edit schedules no push and an explicit save writes nothing', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout', 'Date'], now: 10_000 });
  withStore(t, { [SYNC_KEY]: '0' });
  const { app, sync, calls } = rig();
  app.lines = [line(1)];
  sync.scheduleRemoteSync();
  t.mock.timers.tick(5000);
  for (let i = 0; i < 4; i++) await settle();
  assert.equal(await sync.saveToServer(), null);
  assert.equal(await pushLayout(app, hooks()), null);
  await putResult(app, captureResult(app), hooks());
  assert.deepEqual([calls.put.length, calls.files.length, calls.gets], [0, 0, 0]);
  assert.equal(app.remoteLink.version, 1, 'the link keeps the version it was fetched at');
});

test('sync turned off while a push waits on its debounce: the timer sends nothing', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout', 'Date'], now: 10_000 });
  withStore(t);
  const { app, sync, calls } = rig();
  app.lines = [line(1)];
  sync.scheduleRemoteSync();
  setSyncToServer(false);
  t.mock.timers.tick(2000);
  for (let i = 0; i < 4; i++) await settle();
  assert.deepEqual([calls.put.length, calls.files.length], [0, 0]);
  setSyncToServer(true);
  sync.scheduleRemoteSync();
  t.mock.timers.tick(400);
  for (let i = 0; i < 4; i++) await settle();
  assert.equal(calls.put.length, 1, 'back on, the next edit pushes');
});

test('sync off: a peer\'s update is not pulled, but a deleted project still detaches the editor', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout', 'Date'], now: 10_000 });
  withStore(t, { [SYNC_KEY]: '0' });
  toasts.length = 0;
  const { app, sync, calls, bump } = rig();
  sync.noteServerImage(RECORD);
  sync.onServerProjectEvent({ type: 'project-event', event: 'updated', project: { ...RECORD, version: bump() } }, { url: 'http://s' });
  await settle();
  assert.deepEqual([calls.gets, calls.fetches, calls.loads], [0, 0, 0]);
  let detached = 0;
  Object.assign(app.storage, { newTemporary: () => { detached++; } });
  Object.assign(app, { zoomPan: { syncViewportHeight() {} }, tabs: { reportActive() {}, reportIncognito() {} } });
  // Another server's delete of the same id, then another project's: neither is this one.
  sync.onServerProjectEvent({ type: 'project-event', event: 'deleted', project: { id: 'r1' } }, { url: 'http://other' });
  sync.onServerProjectEvent({ type: 'project-event', event: 'deleted', project: { id: 'r2' } }, { url: 'http://s' });
  assert.equal(detached, 0);
  sync.onServerProjectEvent({ type: 'project-event', event: 'deleted', project: { id: 'r1' } }, { url: 'http://s' });
  assert.equal(app.remoteLink, null, 'the link is dropped');
  assert.equal(detached, 1, 'and the editor is reset once');
  assert.ok(toasts.includes('This server project was deleted'));
});

test('sync off: a linked project is not saved locally and a field write reaches no server', async (t) => {
  withStore(t, { [SYNC_KEY]: '0' });
  const linked = { app: { remoteLink: { address: 'http://s', remoteId: 'r1' } }, activeId: 'p1', temporary: false };
  assert.equal(saveBlockedReason(linked), 'Sync off — not saved');
  assert.equal(saveBlockedReason({ ...linked, app: { remoteLink: null } }), null, 'a local project saves as ever');
  setSyncToServer(true);
  assert.equal(saveBlockedReason(linked), null);
  setSyncToServer(false);
  let asked = 0;
  const c = {
    host: { activeProjectId: 'p1', remoteLink: { address: 'http://s', remoteId: 'r1', version: 1 } },
    storage: { store: { getMeta: () => ({ id: 'p1', address: 'http://s', remoteId: 'r1' }) } },
    getConnections: () => { asked++; return { get: () => null }; },
  };
  await pushProjectFieldToServer(c, 'p1', { name: 'x' }, 'failed');
  assert.equal(asked, 0, 'the connection is never looked up');
});
