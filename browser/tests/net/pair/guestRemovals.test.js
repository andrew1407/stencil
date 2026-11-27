// What a host is told and gives back when guests remove (contracts/pair §6): a guest's delete of a file the
// host held reaches the host's `removed` hook, which no event to guests carries; and a project a guest
// created holds its place in caps.maxGuestProjects only until the host unshares it.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { respond } from '../../../js/net/pair/host/responder.js';
import { seededStore, routeRequest } from '../../helpers/pairRig.js';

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
