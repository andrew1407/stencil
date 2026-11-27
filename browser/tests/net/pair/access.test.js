// A guest's access (contracts/pair §6b) between two PairSessions over a loopback link: the welcome
// names it, the host changes it for that guest alone, a viewer reads but every write is refused and
// changes nothing, and the host's own guest and an unknown word never change.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { RECORD } from '../../helpers/coEditRig.js';
import { ConnectionManager } from '../../../js/net/connectionManager.js';
import { loopbackPair } from '../../../js/net/pair/link.js';
import { PairSession } from '../../../js/net/pair/session.js';
import { PairGuest } from '../../../js/net/pair/tunnel.js';

const SECRET = 'AAECAwQFBgcICQoLDA0ODw';
const ENTRY = {
  record: { ...RECORD, id: 'p1', name: 'Shared', createdAt: 1, updatedAt: 2, version: 0 },
  layout: { lines: [] },
  files: { original: { ext: 'png', bytes: new Uint8Array([1]) } },
};
const until = async (ok, ms = 4000) => {
  const end = Date.now() + ms;
  while (!ok()) { if (Date.now() > end) throw new Error('timed out'); await new Promise((r) => setTimeout(r, 10)); }
};
const refused = async (call) => {
  try { await call(); } catch (e) { return e.status ?? e.code ?? e.message; }
  return 'allowed';
};

// One host and one guest joined with `access` (a word, or a function read at the welcome).
const pair = async (access) => {
  const host = new PairSession({ connections: new ConnectionManager({}), name: 'Host' });
  const address = await host.host({ entries: [ENTRY] });
  const guestConns = new ConnectionManager({});
  const [a, b] = loopbackPair();
  host.addGuestLink(a, { secret: SECRET, access });
  const guest = new PairSession({ connections: guestConns, name: 'Ann' });
  await guest.join(b, { secret: SECRET });
  return { host, guest, conn: guestConns.get(address), done: () => { guest.leave(); host.leave(); } };
};

test('an invite\'s chosen access is the welcome\'s, read as the guest is welcomed', async () => {
  let chosen = 'edit';
  const editor = await pair(() => chosen);
  assert.equal(editor.guest.access, 'edit');
  editor.done();
  chosen = 'view';
  const viewer = await pair(() => chosen);
  assert.equal(viewer.guest.access, 'view');
  assert.equal(viewer.host.peers[0].access, 'view');
  viewer.done();
});

test('a viewer reads every route but each write is 403 and changes nothing', async () => {
  const { host, conn, done } = await pair('view');
  assert.equal((await conn.listProjects()).length, 1);
  assert.equal((await conn.getProject('p1')).project.name, 'Shared');
  assert.equal(await refused(() => conn.updateProject('p1', { name: 'Mine', version: 0 })), 403);
  assert.equal(await refused(() => conn.createProject({ name: 'New' })), 403);
  assert.equal(await refused(() => conn.putFile('p1', 'chat', new Uint8Array([123, 125]), { ext: 'json' })), 403);
  assert.equal(host.store.get('p1').project.name, 'Shared');
  assert.equal(host.store.get('p1').project.version, 0, 'nothing moved');
  done();
});

test('the host changes one guest\'s access: that guest alone is told, and its writes follow', async () => {
  const { host, guest, conn, done } = await pair('edit');
  const id = host.peers[0].id;
  assert.equal(host.setGuestAccess(id, 'view'), true);
  await until(() => guest.access === 'view');
  assert.equal(await refused(() => conn.updateProject('p1', { name: 'Mine', version: 0 })), 403);
  assert.equal(host.setGuestAccess(id, 'edit'), true);
  await until(() => guest.access === 'edit');
  assert.equal((await conn.updateProject('p1', { name: 'Mine', version: 0 })).name, 'Mine');
  assert.equal(host.setGuestAccess(id, 'admin'), false, 'an unknown word');
  assert.equal(host.setGuestAccess('g1', 'view'), false, 'the host\'s own guest is always an editor');
  assert.equal(host.setGuestAccess('nobody', 'view'), false);
  done();
});

test('a guest takes access only as edit or view: a bad welcome word is edit, a bad event is dropped', async () => {
  const [a, b] = loopbackPair();
  const guest = new PairGuest(b, { name: 'Ann', secret: SECRET });
  const opened = guest.open();
  const { PairEndpoint } = await import('../../../js/net/pair/endpoint.js');
  const ep = new PairEndpoint(a, { role: 'host', admitted: () => true, onMessage: () => {}, onClose: () => {} });
  await ep.sendJson('welcome', 0, { v: 1, name: 'Host', linkId: 'abcdefgh1234', access: 'owner' });
  await opened;
  assert.equal(guest.access, 'edit');
  const told = [];
  guest.onAccess((x) => told.push(x));
  await ep.sendJson('event', 2, { type: 'access', access: 'root' });
  await ep.sendJson('event', 4, { type: 'access', access: 'view' });
  await until(() => told.length === 1);
  assert.deepEqual(told, ['view']);
  assert.equal(guest.access, 'view');
  guest.close();
});
