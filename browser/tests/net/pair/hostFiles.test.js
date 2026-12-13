// A guest's file writes on the host (contracts/pair §6, §6a): an `ext` is the server's short
// lowercase word or a 400, and a guest's first picture stays the only one a guest gives, however
// close together two uploads arrive.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { respond } from '../../../js/net/pair/host/responder.js';
import { seededStore, routeRequest } from '../../helpers/pairRig.js';

const asker = (store, guest = { tokens: new Set(['t']), access: 'edit' }) => (req) => respond(store, guest, routeRequest(req, 't'));
const post = (bodyHex, query = 'ext=png&w=1&h=1') => ({ method: 'POST', path: '/projects/p2/files/original', query, bodyHex });

test('an ext outside the server\'s [0-9a-z]{1,8} is refused 400, nothing stored', async () => {
  const store = seededStore();
  const ask = asker(store);
  for (const ext of ['svg%2Bxml', '__proto__', 'abcdefghi', '..%2Fx', '']) {
    const q = ext ? `ext=${ext}&w=1&h=1` : 'ext=&w=1&h=1';
    const res = await ask(post('01', q));
    assert.equal(res.status, ext ? 400 : 201, `ext=${ext}`);
    if (!ext) store.deleteFile('p2', 'original');
  }
  assert.equal(store.getFile('p2', 'original').error, 'noFile');
  assert.equal((await ask(post('01', 'ext=.PNG&w=1&h=1'))).status, 201, 'a dot and capitals fold as the server folds them');
  assert.equal(store.getFile('p2', 'original').file.ext, 'png');
});

test('two guest uploads of a first picture: one is stored, the other refused 403', async () => {
  const store = seededStore();
  const ask = asker(store);
  const [a, b] = await Promise.all([ask(post('0a')), ask(post('0b'))]);
  assert.deepEqual([a.status, b.status].sort(), [201, 403]);
  const kept = a.status === 201 ? 0x0a : 0x0b;
  assert.deepEqual([...store.getFile('p2', 'original').file.bytes], [kept]);
});

test('the host\'s own upload beside a guest\'s: the guest never replaces what the host stored', async () => {
  const store = seededStore();
  const own = asker(store, { own: true, tokens: new Set(['t']), access: 'edit' });
  const guest = asker(store);
  const [h, g] = await Promise.all([own(post('0c')), guest(post('0d'))]);
  assert.equal(h.status, 201);
  if (g.status === 201) assert.fail('the guest\'s bytes would have replaced the host\'s');
  assert.deepEqual([...store.getFile('p2', 'original').file.bytes], [0x0c]);
});

// A guest's delete of a file the host held reaches the host's `removed` hook (§6); a guest-created project
// holds its place in caps.maxGuestProjects only until the host unshares it.
const del = (kind) => routeRequest({ method: 'DELETE', path: `/projects/p1/files/${kind}` }, 't');

test('a guest deleting a file the host held is heard; a missing file, or the host\'s own delete, is not', async () => {
  const store = seededStore();
  await store.putFile('p1', 'variant2', new Uint8Array([1]), { ext: 'png' });
  const heard = [];
  const removed = (id, kind) => heard.push(`${id}/${kind}`);
  const guest = { tokens: new Set(['t']), access: 'edit' };
  assert.equal((await respond(store, guest, del('variant2'), null, { removed })).status, 204);
  assert.equal((await respond(store, guest, del('variant2'), null, { removed })).status, 204, 'gone already: still 204, as the server');
  await store.putFile('p1', 'video', new Uint8Array([2]), { ext: 'mp4' });
  assert.equal((await respond(store, { ...guest, own: true }, del('video'), null, { removed })).status, 204);
  assert.deepEqual(heard, ['p1/variant2']);
});

test('an unshared guest project gives its place in caps.maxGuestProjects back', () => {
  const store = seededStore({ caps: { maxGuestProjects: 1 } });
  const first = store.create({ name: 'A' }, { guest: true });
  assert.ok(first.record);
  assert.equal(store.create({ name: 'B' }, { guest: true }).error, 'full');
  assert.equal(store.create({ name: 'Host own' }).error, undefined, 'the host\'s own create is never counted');
  store.unshare(first.record.id);
  assert.ok(store.create({ name: 'C' }, { guest: true }).record, 'the place is free again');
  store.unshare('p1');
  assert.equal(store.create({ name: 'D' }, { guest: true }).error, 'full', 'unsharing a project no guest made frees none');
});

// A guest polls with if-none-match: an unchanged project answers from its record, its layout never copied.
test('a 304 and a name lookup read the record alone; only a 200 copies the layout', async (t) => {
  const store = seededStore();
  const id = store.ids[0];
  let copies = 0;
  const clone = globalThis.structuredClone;
  globalThis.structuredClone = (v) => { copies += 1; return clone(v); };
  t.after(() => { globalThis.structuredClone = clone; });
  const ask = asker(store);
  const etag = `"v${store.version(id)}"`;
  assert.equal((await ask({ method: 'GET', path: `/projects/${id}`, headers: { 'if-none-match': etag } })).status, 304);
  assert.equal(store.project(id).id, id);
  assert.equal(store.project('nope'), null);
  assert.equal(copies, 0);
  assert.equal((await ask({ method: 'GET', path: `/projects/${id}` })).status, 200);
  assert.ok(copies <= 1);
});
