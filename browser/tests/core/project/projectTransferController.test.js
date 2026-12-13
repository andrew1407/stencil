// ProjectTransferController (js/core/project/transferController.js): the local ↔ server move and
// copy flows, driven against a mocked connection. Rig: helpers/projectTransferRig.js.
import { test, beforeEach, afterEach } from 'node:test';
import assert from 'node:assert/strict';
import { installFetchStub } from '../../helpers/fetchStub.js';
import { FAKE_DATA_URL, FakeFileReader, makeConn, makeRig } from '../../helpers/projectTransferRig.js';

let fetchStub;
beforeEach(() => {
  globalThis.FileReader = FakeFileReader;
  fetchStub = installFetchStub({ blob: new Blob([new Uint8Array([1, 2, 3])], { type: 'image/png' }) });
});
afterEach(() => {
  delete globalThis.FileReader;
  fetchStub.restore();
});

test('moveProjectToServer creates the project remotely and links the local copy', async () => {
  // The original upload bumps the created v1 to v2, exactly what the re-read finds.
  const conn = makeConn(undefined, {
    getProject: async (id) => { conn.calls.push(['getProject', id]); return { project: { id, version: 2 }, layout: {} }; },
  });
  const { ctrl, calls, host } = makeRig({
    conn,
    meta: { color: '#abcdef', source: 'https://img/x.png' },
    payload: { image: FAKE_DATA_URL, layout: { imageWidth: 10, imageHeight: 20, lines: [{ points: [] }] } },
  });
  host.activeProjectId = 'p1';

  const remoteId = await ctrl.moveProjectToServer('p1', conn.url);

  assert.equal(remoteId, 'r1');
  // The active project is flushed before its bytes are read.
  assert.deepEqual(calls[0], ['storage.save']);
  const kinds = conn.calls.map(c => c[0]);
  assert.deepEqual(kinds, ['createProject', 'putFile', 'getProject', 'updateProject'],
    'create + original upload + version re-read + layout push');
  assert.equal(conn.calls[0][1].name, 'Local');
  assert.equal(conn.calls[0][1].color, '#abcdef');
  assert.equal(conn.calls[1][3] instanceof Uint8Array, true, 'the data URL was decoded to raw bytes');
  // The local record is relinked (same id, server address + remote id + bumped version).
  const upsert = calls.find(c => c[0] === 'upsert');
  assert.equal(upsert[1].id, 'p1');
  assert.equal(upsert[1].address, conn.url);
  assert.equal(upsert[1].remoteId, 'r1');
  assert.equal(upsert[1].remoteVersion, 3, 'adopts the layout save\'s bumped version (2 + 1)');
  // The open session follows the link and the UI repaints.
  assert.deepEqual(host.remoteLink, { address: conn.url, remoteId: 'r1', version: 3 });
  assert.ok(calls.some(c => c[0] === 'updateProjectTitle'));
  assert.ok(calls.some(c => c[0] === 'projectsChanged' && c[1].id === 'p1'));
});

test('copyProjectToServer defaults the name to "<name>-copy" and leaves the local project untouched', async () => {
  const conn = makeConn();
  const { ctrl, calls, host } = makeRig({ conn, payload: {} });
  host.activeProjectId = 'other';

  const remoteId = await ctrl.copyProjectToServer('p1', conn.url);

  assert.equal(remoteId, 'r1');
  assert.equal(conn.calls[0][1].name, 'Local-copy');
  assert.ok(!calls.some(c => c[0] === 'upsert'), 'a copy never rewrites the local record');
  assert.equal(host.remoteLink, null, 'the session is not relinked by a copy');
  // No image payload → no original upload; the layout push still lands.
  assert.deepEqual(conn.calls.map(c => c[0]), ['createProject', 'updateProject']);
});

test('an explicit copy name overrides the "-copy" default', async () => {
  const conn = makeConn();
  const { ctrl } = makeRig({ conn, payload: {} });
  await ctrl.copyProjectToServer('p1', conn.url, { name: 'Renamed' });
  assert.equal(conn.calls[0][1].name, 'Renamed');
});

test('moveProjectToLocal imports the server project, deletes it remotely, and follows the open session', async () => {
  const conn = makeConn();
  const { ctrl, calls, host } = makeRig({ conn });
  host.activeProjectId = 'cache-1';
  host.remoteLink = { address: conn.url, remoteId: 'srv-9', version: 3 };

  const newId = await ctrl.moveProjectToLocal({ id: 'srv-9', serverUrl: conn.url, name: 'Remote' });

  assert.equal(newId, 'new-local');
  assert.ok(conn.calls.some(c => c[0] === 'deleteProject' && c[1] === 'srv-9'), 'a move removes the server copy');
  const upsert = calls.find(c => c[0] === 'upsert');
  assert.equal(upsert[1].id, 'new-local');
  assert.equal(upsert[1].name, 'Remote', 'a move keeps the server name (no -copy)');
  assert.equal(upsert[1].address, null, 'the import is detached — no server link');
  assert.equal(upsert[1].remoteId, null);
  assert.equal(upsert[2].image, FAKE_DATA_URL, 'the fetched original is stored as a data URL');
  // The stale local cache of the open session is dropped and the editor switches over.
  assert.ok(calls.some(c => c[0] === 'remove' && c[1] === 'cache-1'));
  assert.ok(calls.some(c => c[0] === 'storage.loadProject' && c[1] === 'new-local'));
});

test('copyServerProjectToLocal keeps the server copy and names the local one "<base>-copy"', async () => {
  const conn = makeConn();
  const { ctrl, calls } = makeRig({ conn });

  const newId = await ctrl.copyServerProjectToLocal({ id: 'srv-9', serverUrl: conn.url, name: 'Remote' });

  assert.equal(newId, 'new-local');
  assert.ok(!conn.calls.some(c => c[0] === 'deleteProject'), 'a copy leaves the server project in place');
  const upsert = calls.find(c => c[0] === 'upsert');
  assert.equal(upsert[1].name, 'Remote-copy');
  // Page format + formulas defaults are carried into the detached layout.
  assert.equal(upsert[2].layout.pageSize, 'A3');
  assert.equal(upsert[2].layout.imageWidth, 4);
});

test('copyServerProjectToIncognito flushes, resets, and loads the image as an unlinked incognito session', async () => {
  const conn = makeConn();
  const { ctrl, calls, storage } = makeRig({ conn });

  await ctrl.copyServerProjectToIncognito({ id: 'srv-9', serverUrl: conn.url });

  assert.equal(storage.incognito, true);
  const order = calls.map(c => c[0]);
  assert.ok(order.indexOf('storage.save') < order.indexOf('newEditor'), 'current project flushed first');
  const load = calls.find(c => c[0] === 'loadImageFromFile');
  assert.ok(load[1] instanceof File);
  assert.equal(load[2].adoptLayout, true, 'annotations adopt without linking');
  assert.equal(load[2].remoteId, undefined, 'no server link rides the incognito copy');
});


// A pair address names a link of this tab alone (contracts/pair §9): it never rides a launch URL.
test('openRemoteProjectInNewTab opens a server project, and refuses a paired host\'s', (t) => {
  const opened = [];
  const saved = { location: globalThis.location, window: globalThis.window };
  Object.assign(globalThis, { location: { origin: 'https://app.example', pathname: '/' }, window: { open: (url) => opened.push(url) } });
  t.after(() => Object.assign(globalThis, saved));
  const { ctrl } = makeRig({ conn: makeConn() });
  let closed = 0;
  assert.equal(ctrl.openRemoteProjectInNewTab({ id: 'r1', serverUrl: 'https://ab12cd34.pair.invalid', version: 3 }, { close: () => { closed += 1; } }), false);
  assert.deepEqual([opened, closed], [[], 1], 'no tab opens, and the pre-opened one closes');
  assert.equal(ctrl.openRemoteProjectInNewTab({ id: 'r1', serverUrl: 'https://srv.example', version: 3 }), true);
  assert.equal(opened.length, 1);
  assert.ok(!opened[0].includes('pair.invalid'));
});

test('removeProject drops the guest\'s link to its host along with the local project', () => {
  const { ctrl, host } = makeRig({ conn: makeConn() });
  const gone = [];
  host.pairing = { unshare: (id) => gone.push(['unshare', id]), links: { forget: (id) => gone.push(['forget', id]) } };
  ctrl.removeProject('p1');
  assert.deepEqual(gone, [['unshare', 'p1'], ['forget', 'p1']]);
});
