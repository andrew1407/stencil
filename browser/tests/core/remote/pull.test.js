// js/core/remote/pull.js: the server's original is fetched before the http(s) source, a peer's
// rename lands in the store without an echo, and a download that outlives the project is dropped.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom } from '../../helpers/dom.js';

installDom();
const { RemotePull } = await import('../../../js/core/remote/pull.js');
const { netPorts } = await import('../../../js/net/ports.js');
const { normalizeKeywords } = await import('../../../js/core/project/meta/projectNaming.js');

const PNG = () => new Blob([new Uint8Array([1])], { type: 'image/png' });

test('fetchRemoteOriginal: the stored original first, the http(s) source only when there is none', async () => {
  const fetched = [];
  const savedFetch = globalThis.fetch;
  globalThis.fetch = async (url) => { fetched.push(url); return { ok: true, blob: async () => PNG(), headers: new Map() }; };
  try {
    const pull = new RemotePull({ net: netPorts });
    const stored = await pull.fetchRemoteOriginal({ fetchFile: async () => PNG() }, 'r1', 'https://pics/a.png');
    assert.equal(stored?.type, 'image/png');
    assert.deepEqual(fetched, [], 'the source is not asked while the server holds the original');
    const gone = { fetchFile: async () => { throw new Error('404'); } };
    assert.ok(await pull.fetchRemoteOriginal(gone, 'r1', 'https://pics/a.png'));
    assert.deepEqual(fetched, ['https://pics/a.png']);
    assert.equal(await pull.fetchRemoteOriginal(gone, 'r1', 'data:image/png;base64,AA=='), null, 'only an http(s) source is refetched');
  } finally { globalThis.fetch = savedFetch; }
});

test('adoptPeerName: renames through the store once, never for the same name or no project', () => {
  const renames = [];
  let titles = 0;
  const app = {
    activeProjectId: 'p1', imageBaseName: 'old',
    storage: { store: { getMeta: () => ({ name: 'old' }), rename: (id, name) => renames.push([id, name]) } },
    updateProjectTitle: () => { titles++; },
  };
  const pull = new RemotePull(app);
  pull.adoptPeerName('old');
  pull.adoptPeerName('');
  assert.deepEqual(renames, []);
  pull.adoptPeerName('new');
  assert.deepEqual(renames, [['p1', 'new']]);
  assert.equal(app.imageBaseName, 'new');
  assert.equal(titles, 1);
  app.activeProjectId = null;
  pull.adoptPeerName('newer');
  assert.deepEqual(renames, [['p1', 'new']], 'a temporary editor has no row to rename');
});

test('reloadPicture: a download that lands after the editor left the project loads nothing', async () => {
  let loads = 0;
  globalThis.FileReader = class { readAsDataURL() { loads++; } };
  const app = { imageBaseName: 'img', imageSource: null, storage: { temporary: true, incognito: false }, tabs: { reportActive() {} } };
  const pull = new RemotePull(app);
  const conn = { fetchFile: async () => PNG() };
  const link = { address: 'http://s', remoteId: 'r1', version: 1 };
  assert.equal(await pull.reloadPicture(conn, link, { project: {} }, () => false), false);
  assert.equal(loads, 0);
});

test('resumed: the linked record is read once and judged as an updated event; another server is not asked', async () => {
  const app = { remoteLink: { address: 'http://s', remoteId: 'r1', version: 3 } };
  const pull = new RemotePull(app);
  const judged = [];
  let reads = 0;
  const conn = { url: 'http://s', getProject: async (id) => { reads++; return { project: { id, version: 5 } }; } };
  await pull.resumed({ ...conn, url: 'http://other' }, (m) => judged.push(m));
  assert.equal(reads, 0);
  await pull.resumed(conn, (m) => judged.push(m));
  assert.deepEqual(judged, [{ type: 'project-event', event: 'updated', project: { id: 'r1', version: 5 } }]);
  await pull.resumed({ url: 'http://s', getProject: async () => { throw new Error('down'); } }, (m) => judged.push(m));
  assert.equal(judged.length, 1, 'a failed read judges nothing');
});

test('adoptPeerMeta: a peer\'s colour, description and keywords reach the store once, the same ones never', () => {
  const meta = { name: 'n', color: '', description: '', keywords: [] };
  const writes = [];
  const app = {
    activeProjectId: 'p1', imageBaseName: 'n',
    storage: { store: {
      getMeta: () => meta, rename: () => {},
      setColor: (id, v) => { writes.push(['color', v]); meta.color = v; },
      setDescription: (id, v) => { writes.push(['description', v]); meta.description = v; },
      setKeywords: (id, v) => { writes.push(['keywords', v]); meta.keywords = v; },
    } },
    updateProjectTitle: () => {},
  };
  const pull = new RemotePull(app);
  pull.adoptPeerMeta({ name: 'n', color: '#ff8800', description: 'words', keywords: ['a', 'b'] });
  assert.deepEqual(writes, [['color', '#ff8800'], ['description', 'words'], ['keywords', ['a', 'b']]]);
  pull.adoptPeerMeta({ name: 'n', color: '#ff8800', description: 'words', keywords: ['a', 'b'] });
  assert.equal(writes.length, 3, 'nothing changed, nothing written');
  pull.adoptPeerMeta({ name: 'n' });
  assert.deepEqual(writes.slice(3), [['color', ''], ['description', ''], ['keywords', []]], 'an omitted field is an empty one');
});

test('adoptPeerMeta: a colour that is no hex is none, a spelling of the stored one is no change, a name that is no text is ignored', () => {
  const meta = { name: 'n', color: '#ff8800', description: '', keywords: [] };
  const writes = [];
  const app = {
    activeProjectId: 'p1', imageBaseName: 'n',
    storage: { store: {
      getMeta: () => meta, rename: (id, v) => { writes.push(['name', v]); meta.name = v; },
      setColor: (id, v) => { writes.push(['color', v]); meta.color = v; },
      setDescription: () => {}, setKeywords: () => {},
    } },
    updateProjectTitle: () => {},
  };
  const pull = new RemotePull(app);
  pull.adoptPeerMeta({ name: 'n', color: '#FF8800' });
  pull.adoptPeerMeta({ name: 'n', color: 'f80' });
  assert.deepEqual(writes, [], 'the same colour, spelled another way');
  for (const color of ['red;background:url(//x)', { toString: () => '#000000' }, 7, ['#000000'], '#12345']) {
    meta.color = '#ff8800';
    writes.length = 0;
    pull.adoptPeerMeta({ name: 'n', color });
    assert.deepEqual(writes, [['color', '']], String(color));
  }
  writes.length = 0;
  for (const name of [{ a: 1 }, 7, ['x'], true]) pull.adoptPeerMeta({ name, color: '' });
  assert.deepEqual([writes, app.imageBaseName], [[], 'n']);
});

// The store trims a description and normalises keywords (projectsStore.js): judged as it keeps them, a peer's
// project that differs only in that spelling is adopted once, not re-written and re-broadcast on every pull.
test('adoptPeerMeta: a peer\'s untrimmed description and unnormalised keywords are adopted once', () => {
  const meta = { name: 'n', color: '', description: '', keywords: [] };
  const writes = [];
  const broadcasts = [];
  const app = {
    activeProjectId: 'p1', imageBaseName: 'n',
    storage: { store: {
      getMeta: () => meta, rename: () => {},
      setColor: (id, v) => { writes.push('color'); meta.color = v; },
      setDescription: (id, v) => { writes.push('description'); meta.description = String(v ?? '').trim(); },
      setKeywords: (id, v) => { writes.push('keywords'); meta.keywords = normalizeKeywords(v); },
    } },
    tabs: { projectsChanged: (m) => broadcasts.push(m) },
    updateProjectTitle: () => {},
  };
  const peer = { name: 'n', description: '  words \n', keywords: [' a', 'A', '', 'b '] };
  const pull = new RemotePull(app);
  pull.adoptPeerMeta(peer);
  assert.deepEqual([meta.description, meta.keywords], ['words', ['a', 'b']]);
  pull.adoptPeerMeta(peer);
  pull.adoptPeerMeta(peer);
  assert.deepEqual(writes, ['description', 'keywords'], 'written once');
  assert.equal(broadcasts.length, 1, 'and told to the other tabs once');
});
