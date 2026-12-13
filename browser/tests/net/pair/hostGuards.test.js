// What a peer cannot do to a host or a guest (contracts/pair §4–§6, §8): an `ext` that names no type, a
// field of the wrong type or a record too large for one event (a guest's write or the host's own share), tokens and chat
// messages past their caps, a share that would reset a version and more requests than `maxStreams`. The link's own
// guards (names, answers, stalled writers, joins, invites) are in hostGuards-link.test.js.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { loopbackPair } from '../../../js/net/pair/link.js';
import { PairHost } from '../../../js/net/pair/host/guests.js';
import { PairGuest } from '../../../js/net/pair/tunnel.js';
import { respond, contentTypeForExt } from '../../../js/net/pair/host/responder.js';
import { jsonBytes } from '../../../js/net/pair/endpoint.js';
import { seededStore, routeRequest, SECRET } from '../../helpers/pairRig.js';

const tick = (ms = 5) => new Promise((r) => setTimeout(r, ms));
const text = (res) => JSON.parse(new TextDecoder().decode(res.body));
const peerOf = (store, extra = {}) => {
  const guest = { tokens: new Set(['t']), access: 'edit', ...extra };
  return { guest, ask: (req, chat) => respond(store, guest, routeRequest(req, 't'), chat) };
};

test('an ext is a peer\'s word: `__proto__` is refused, and names no type', async () => {
  const store = seededStore();
  const { ask } = peerOf(store);
  assert.equal((await ask({ method: 'POST', path: '/projects/p2/files/result', query: 'ext=__proto__', bodyHex: '0102' })).status, 400);
  assert.equal(contentTypeForExt('__proto__'), 'application/octet-stream', 'a string, so every reader\'s head stays valid');
});

test('a record that could not ride one event is refused before it is stored or announced', async () => {
  const store = seededStore();
  const events = [];
  store.onEvent((e) => events.push(e));
  const { ask } = peerOf(store);
  const huge = 'd'.repeat(PAIR.caps.maxRecordBytes);
  assert.equal((await ask({ method: 'PUT', path: '/projects/p1', json: { description: huge, version: 3 } })).status, 400);
  assert.equal((await ask({ method: 'POST', path: '/projects', json: { name: 'A', description: huge } })).status, 400);
  assert.deepEqual(events, [], 'nothing reaches the guests, whose links a 64 KiB event would close');
  assert.equal(store.version('p1'), 3);
  assert.equal(store.chargedBytes, 0);
});

test('the host\'s own project whose record could not ride one event is refused, not shared', () => {
  const store = seededStore();
  const events = [];
  store.onEvent((e) => events.push(e));
  const big = { id: 'big', name: 'Notes', description: 'd'.repeat(PAIR.caps.maxRecordBytes), createdAt: 1, updatedAt: 1 };
  assert.equal(store.share({ record: big }), null);
  assert.equal(store.has('big'), false, 'no guest could ever be told of it');
  assert.equal(store.get('big'), null);
  assert.deepEqual(events, []);
  assert.equal(store.share({ record: { ...big, description: 'short' } }).id, 'big', 'once it fits, it shares');
});

test('a lone surrogate never reaches the wire as an escape a strict reader refuses', async () => {
  assert.equal(new TextDecoder().decode(jsonBytes({ name: 'a\ud83d' })), '{"name":"a�"}');
  const store = seededStore();
  const { ask } = peerOf(store);
  const put = await ask({ method: 'PUT', path: '/projects/p1', json: { name: 'x\ud800', version: 3 } });
  assert.equal(text(put).name, 'x�', 'and a stored name is made whole');
});

test('a link keeps its newest token.maxPerLink tokens: an older one stops working', async () => {
  const store = seededStore();
  const guest = { tokens: new Set(), access: 'view' };
  const mint = async () => text(await respond(store, guest, routeRequest({ method: 'POST', path: '/auth/token', auth: 'none' }))).token;
  const first = await mint();
  for (let i = 0; i < PAIR.token.maxPerLink; i++) await mint();
  assert.equal(guest.tokens.size, PAIR.token.maxPerLink);
  const list = (token) => respond(store, guest, routeRequest({ method: 'GET', path: '/projects' }, token));
  assert.equal((await list(first)).status, 401);
  assert.equal((await list([...guest.tokens].at(-1))).status, 200);
});

test('the shared chat takes a string, and no more than caps.maxChatPending wait at once', async () => {
  const [a, b] = loopbackPair();
  const posts = [];
  const host = new PairHost(seededStore({ caps: { maxChatPendingPerGuest: PAIR.caps.maxChatPending } }), { name: 'Host', onChat: (p) => posts.push(p) });
  host.addLink(a, { access: 'view', secret: SECRET });
  const guest = new PairGuest(b, { name: 'Ann', secret: SECRET });
  await guest.open();
  host.chat.share([]);
  const call = async (path, init = {}) => guest.fetchImpl(guest.address + path, init);
  const token = (await (await call('/auth/token', { method: 'POST' })).json()).token;
  const post = (body) => call('/pair/chat', { method: 'POST', headers: { authorization: `Bearer ${token}` }, body: JSON.stringify(body) });
  assert.equal((await post({ text: 5 })).status, 400, 'a number is not a message');
  for (let i = 0; i < PAIR.caps.maxChatPending; i++) assert.equal((await post({ text: `q${i}` })).status, 202);
  const over = await post({ text: 'one too many' });
  assert.equal(over.status, 429);
  assert.equal((await over.json()).code, 'rateLimited');
  assert.equal(posts.length, PAIR.caps.maxChatPending, 'the refused one is not queued');
  assert.equal((await post({ text: 5 })).status, 429, 'a busy host never reads the body');
  posts[0].done();
  posts[0].done();   // counted once
  assert.equal((await post({ text: 'room again' })).status, 202);
  assert.equal((await post({ text: 'full again' })).status, 429);
  guest.close(); host.close();
});

test('sharing a project already shared keeps its entry: the version never goes back', async () => {
  const store = seededStore();
  const { ask } = peerOf(store);
  await ask({ method: 'PUT', path: '/projects/p1', json: { name: 'Renamed', version: 3 } });
  const rec = store.share({ record: { id: 'p1', name: 'Shared' }, layout: null });
  assert.equal(rec.version, 4);
  assert.equal(store.get('p1').project.name, 'Renamed');
  assert.equal(store.getFile('p1', 'original').file.bytes.byteLength, 3, 'its files stay too');
});

test('a guest never opens more than maxStreams requests: the rest wait their turn, and all are answered', async (t) => {
  const store = seededStore();
  await store.putFile('p1', 'result', new Uint8Array(200_000), { ext: 'png' });
  const [a, b] = loopbackPair();
  const host = new PairHost(store, { name: 'Host' });
  host.addLink(a, { access: 'edit', secret: SECRET });
  const guest = new PairGuest(b, { name: 'Ann', secret: SECRET });
  t.after(() => { guest.close(); host.close(); });
  await guest.open();
  const token = (await (await guest.fetchImpl(`${guest.address}/auth/token`, { method: 'POST' })).json()).token;
  let most = 0;
  const get = async () => {
    const p = guest.fetchImpl(`${guest.address}/projects/p1/files/result`, { headers: { authorization: `Bearer ${token}` } });
    await tick(0);
    most = Math.max(most, guest.pendingCount);
    return (await p).status;
  };
  const statuses = await Promise.all(Array.from({ length: PAIR.caps.maxStreams * 3 }, get));
  assert.deepEqual([...new Set(statuses)], [200], 'none was lost to tooManyStreams');
  assert.ok(most <= PAIR.caps.maxStreams, `at most ${PAIR.caps.maxStreams} open, saw ${most}`);
  assert.equal(guest.closed, false);
  const ac = new AbortController();
  const held = Array.from({ length: PAIR.caps.maxStreams + 1 }, () => guest.fetchImpl(`${guest.address}/projects/p1/files/result`,
    { headers: { authorization: `Bearer ${token}` }, signal: ac.signal }).then(() => 'ok', (e) => e.name));
  ac.abort();
  assert.ok((await Promise.all(held)).every((r) => r === 'AbortError'), 'an abort reaches a request still waiting for its place');
});
