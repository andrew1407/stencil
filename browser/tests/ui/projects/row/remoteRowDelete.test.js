// A server row's delete, its thumbnail and its badge (js/ui/projects/row/remoteRow.js, localRow.js): a refused delete
// gives the list back — the removal hold ends, so later refreshes land — a paired host's `source` is never fetched,
// and a record's strings reach the row as text.
import test from 'node:test';
import assert from 'node:assert/strict';
import { mountProjectsModal } from '../../../helpers/projectsModalRig.js';

const SERVER = 'https://srv.example';
const HOST = 'https://ab12cd34.pair.invalid';
const flush = async () => { for (let i = 0; i < 20; i++) await Promise.resolve(); };
const record = (extra) => ({ id: 'r1', name: 'Shared', serverUrl: SERVER, hasImage: false, createdAt: 1, updatedAt: 1, version: 1, ...extra });

const mount = async (t, { rec, conn = null }) => {
  const heard = {};
  const metas = [{ id: 'a', name: 'Alpha', updatedAt: 2 }];
  const app = {
    confirm: async () => true,
    connections: { urls: [rec.serverUrl], has: () => true, get: () => conn, remoteProjects: async () => [rec] },
    tabs: { onProjectsChanged() {}, onPeers: (cb) => { heard.peers = cb; }, onIncognitoPeers() {}, whenReady: () => new Promise(() => {}) },
  };
  const m = await mountProjectsModal(t, { metas, mode: 'none', app });
  m.change('projects-filter', 'all');
  await flush();
  m.change('projects-filter', 'all');
  return { m, metas, heard, row: () => m.rows().find((r) => r.classList.contains('project-remote')) };
};
const settle = async (m) => { for (let i = 0; i < 6; i++) { await flush(); for (const { fn } of m.timers.splice(0)) fn(); } await flush(); };

test('a refused delete ends the removal hold: the row is back and a later refresh lands', async (t) => {
  const notes = [];
  const { m, metas, heard, row } = await mount(t, { rec: record(), conn: { deleteProject: async () => { throw new Error('offline'); } } });
  m.doc.body.insertAdjacentHTML('beforeend', '<div id="notify-balloon"></div>');
  m.doc.getElementById('notify-balloon').notify = (text, kind) => notes.push([text, kind]);
  const done = row()._menuItems().find((it) => it?.label === 'Delete from server').onClick();
  await settle(m);
  await done;
  assert.deepEqual(notes, [['Could not delete — offline', 'fail']]);
  assert.ok(row(), 'the server row is listed again');
  metas.push({ id: 'b', name: 'Beta', updatedAt: 3 });
  m.$('projects-modal-overlay').classList.add('modal-open');
  heard.peers([]);
  assert.ok(m.keys().includes('local:b'), 'a refresh after the failure is not refused');
});

const thumbSrc = (row) => row.children.find((c) => c.classList.contains('project-thumb')).children.find((c) => c.tagName === 'IMG')?.src;

test('a server row with no stored picture shows its source; a paired host\'s source is never requested', async (t) => {
  const source = 'http://192.168.1.1/admin.png';
  const server = await mount(t, { rec: record({ source }) });
  assert.equal(thumbSrc(server.row()), source);
  const paired = await mount(t, { rec: record({ source, serverUrl: HOST }) });
  assert.ok(paired.row(), 'the host row is listed');
  assert.equal(thumbSrc(paired.row()), undefined, 'no <img> is pointed at the peer\'s address');
});

// A guest's stand-in for a host's project: the row menu refuses as the batch bar and the console do.
test('a guest\'s stand-in for its host\'s project is not removed from its row menu', async (t) => {
  const notes = [], calls = [], asked = [];
  const app = {
    confirm: async (message) => { asked.push(message); return true; },
    pairing: { state: { role: 'guest', address: HOST }, links: { hosts: (id) => id === 'a', withLink: (m) => m, linkOf: () => null } },
    projectTransfer: new Proxy({}, { get: (_, name) => (...args) => { calls.push([name, ...args]); } }),
  };
  const m = await mountProjectsModal(t, { metas: [{ id: 'a', name: 'Theirs', updatedAt: 2 }, { id: 'b', name: 'Mine', updatedAt: 1, remoteId: 'r9', address: HOST }], mode: 'none', app });
  m.doc.body.insertAdjacentHTML('beforeend', '<div id="notify-balloon"></div>');
  m.$('notify-balloon').notify = (text, kind) => notes.push([text, kind]);
  m.change('projects-filter', 'all');
  const [theirs, mine] = ['a', 'b'].map((id) => m.rows().find((r) => r.dataset.id === id));
  await theirs._menuItems().find((it) => it?.label === 'Remove').onClick();
  assert.deepEqual(notes, [['Only the host can replace or remove the host\'s image', 'fail']]);
  assert.deepEqual([asked, calls], [[], []], 'nothing was asked and nothing removed');
  const done = mine._menuItems().find((it) => it?.label === 'Remove').onClick();
  await settle(m);
  await done;
  assert.deepEqual(asked, ['Remove the local copy of "Mine"? It stays with the paired host.'], 'its own project goes, the pair address unprinted');
  assert.deepEqual(calls, [['removeProject', 'b']]);
});

// A row's badge prints where the project lives: a server's address as its record says it, a paired host by
// the name it gave itself. Both reach the row as text; so does the project's own name.
test('a hostile server address, host name and project name are text in a row', async (t) => {
  const { descendants } = await import('../../../helpers/menuDom.js');
  const hostile = '"><img src=x onerror=alert(1)>';
  const escaped = '&quot;&gt;&lt;img src=x onerror=alert(1)&gt;';
  const badgeOf = (row) => descendants(row).find((n) => n.classList.contains('project-remote-badge'));
  const made = (row) => descendants(row).filter((n) => n.tagName === 'IMG' && !n.classList.contains('project-thumb-img'));

  const server = await mount(t, { rec: record({ name: hostile, serverUrl: `${SERVER}/${hostile}` }) });
  assert.deepEqual(made(server.row()), [], 'a server row makes no element from its record');
  assert.equal(badgeOf(server.row()).children.at(-1).textContent, `${SERVER}/${escaped}`);

  const pairing = { state: { role: 'guest', status: 'joined', address: HOST, peerName: hostile }, links: { hosts: () => false, withLink: (m) => m, linkOf: () => null } };
  const metas = [
    { id: 'a', name: hostile, updatedAt: 2, remoteId: 'r1', address: `${SERVER}/${hostile}` },
    { id: 'b', name: 'Theirs', updatedAt: 1, remoteId: 'r2', address: HOST },
  ];
  const m = await mountProjectsModal(t, { metas, mode: 'none', app: { pairing } });
  m.change('projects-filter', 'all');
  const [linked, paired] = ['a', 'b'].map((id) => m.rows().find((r) => r.dataset.id === id));
  assert.deepEqual([made(linked), made(paired)], [[], []], 'nor does a linked local row');
  assert.equal(badgeOf(linked).children.at(-1).textContent, `${SERVER}/${escaped}`);
  assert.equal(badgeOf(paired).children.at(-1).textContent, `Host · ${escaped}`, 'the host is named by what it called itself');
});
