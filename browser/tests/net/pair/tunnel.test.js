// The real ServerConnection over a loopback pairing: handshake, list, the version guard's 409,
// file bytes both ways, the live feed, the hello's refusals and the teardown counts — and a raw
// peer that streams before its welcome, or floods a host whose outbox is stalled.
import { test } from 'node:test';
import assert from 'node:assert';
import { loopbackPair } from '../../../js/net/pair/link.js';
import { PairHost } from '../../../js/net/pair/host/guests.js';
import { PairGuest } from '../../../js/net/pair/tunnel.js';
import { ServerConnection } from '../../../js/net/serverConnection.js';
import { ConnectionManager } from '../../../js/net/connectionManager.js';
import { PairSession } from '../../../js/net/pair/session.js';
import { chunkMessage, jsonBytes } from '../../../js/net/pair/endpoint.js';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { seededStore, streamBody, SECRET } from '../../helpers/pairRig.js';
import { until } from '../../helpers/timers.js';

const pairUp = async ({ secret = SECRET, guestSecret = SECRET, timing } = {}) => {
  const store = seededStore();
  const changes = [];
  const host = new PairHost(store, { name: 'Host', onChange: (c) => changes.push(c) });
  const [a, b] = loopbackPair();
  host.addLink(a, { access: 'edit', secret, timing });
  const guest = new PairGuest(b, { name: 'Ann', clientId: 'c1', secret: guestSecret, timing });
  return { store, host, guest, changes, welcome: guest.open() };
};

const connect = async (guest) => {
  const conn = new ServerConnection(guest.address, { fetchImpl: guest.fetchImpl, WebSocketImpl: guest.WebSocketImpl });
  await conn.handshake();
  return conn;
};

test('a guest connection lists, reads and saves the host\'s shared projects', async () => {
  const { host, guest, welcome, changes } = await pairUp();
  const w = await welcome;
  assert.equal(w.name, 'Host');
  assert.match(guest.address, /^https:\/\/[a-z0-9]+\.pair\.invalid$/);
  const conn = await connect(guest);
  assert.equal(conn.status, 'connected');
  const list = await conn.listProjects();
  assert.deepEqual(list.map((p) => p.id), ['p1', 'p2']);
  assert.equal(list[0].serverUrl, guest.address);
  const full = await conn.getProject('p1');
  assert.equal(full.project.version, 3);
  const saved = await conn.updateProject('p1', { layout: { lines: [{ a: 1 }] }, version: 3 });
  assert.equal(saved.version, 4);
  await assert.rejects(conn.updateProject('p1', { layout: {}, version: 3 }), (e) => e.status === 409);
  assert.deepEqual(changes.map((c) => c.type), ['joined']);
  conn.close(); guest.close(); host.close();
});

test('file bytes cross both ways and the original hash comes back', async () => {
  const { host, guest, welcome } = await pairUp();
  await welcome;
  const conn = await connect(guest);
  const blob = await conn.fetchFile('p1', 'original');
  assert.equal(blob.type, 'image/png');
  assert.deepEqual([...new Uint8Array(await blob.arrayBuffer())], [1, 2, 3]);
  const big = new Uint8Array(200_000).map((_, i) => i & 255);
  await conn.putFile('p2', 'original', big, { ext: 'png', w: 10, h: 20 });
  const back = await conn.fetchFile('p2', 'original');
  assert.equal(back.size, big.length);
  assert.equal((await conn.getProject('p2')).project.imageW, 10);
  conn.close(); guest.close(); host.close();
});

test('a write reaches every guest\'s live feed, the writer\'s included', async () => {
  const { host, guest, welcome, store } = await pairUp();
  await welcome;
  const conn = await connect(guest);
  const seen = [];
  conn.onEvent((m) => seen.push(m));
  await until(() => guest.socketCount === 1, 'the live feed opened');
  store.update('p1', { name: 'From host', version: 3 });
  await conn.updateProject('p1', { name: 'From guest', version: 4 });
  await until(() => seen.length === 2, 'both updates heard');
  assert.deepEqual(seen.map((m) => [m.event, m.project.name, m.project.version]), [['updated', 'From host', 4], ['updated', 'From guest', 5]]);
  conn.close(); guest.close(); host.close();
});

test('a wrong secret is refused with badSecret and nothing is served', async () => {
  const { host, guest, welcome } = await pairUp({ guestSecret: 'nope' });
  await assert.rejects(welcome, (e) => e.code === 'badSecret');
  assert.equal(guest.closed, true);
  await until(() => host.linkCount === 0, 'the host dropped the refused link');
  host.close();
});

test('a link with no invite secret is refused: only an invite lets a guest in', async () => {
  const no = await pairUp({ secret: '', guestSecret: '' });
  await assert.rejects(no.welcome, (e) => e.code === 'refused');
  assert.equal(no.host.guests.length, 0);
  no.host.close();
});

test('the host leaving closes the guest: requests reject, the feed drops, timers and listeners go', async () => {
  const { host, guest, welcome } = await pairUp();
  await welcome;
  const conn = await connect(guest);
  const ended = [];
  guest.onClose((c) => ended.push(c));
  await until(() => guest.socketCount === 1, 'the live feed opened');
  host.close('leaving');
  await until(() => ended.length === 1 && guest.socketCount === 0, 'the guest heard the host leave');
  assert.deepEqual(ended, ['leaving']);
  assert.equal(guest.pendingCount, 0);
  assert.equal(guest.socketCount, 0);
  assert.equal(host.linkCount, 0);
  await assert.rejects(conn.getProject('p1'));
  conn.close();
});

test('a frame over a cap closes the link with its code', async () => {
  const store = seededStore();
  const host = new PairHost(store, { name: 'Host' });
  const [a, b] = loopbackPair();
  const closed = new Promise((r) => b.onClose(r));
  host.addLink(a, { access: 'edit', secret: SECRET, caps: { maxJsonBytes: 8 } });
  b.send(new Uint8Array([1, 1, 0, 0, 0, 0, 0, 0, 0, 12, ...new TextEncoder().encode('{"v":1,"x":1}').slice(0, 12)]));
  assert.equal(await closed, 'jsonTooLarge');
  host.close();
});

test('a silent link closes as idle', async () => {
  const store = seededStore();
  const host = new PairHost(store, { name: 'Host' });
  const [a, b] = loopbackPair();
  b.onMessage(() => {});
  const closed = new Promise((r) => b.onClose(r));
  host.addLink(a, { access: 'edit', secret: SECRET, timing: { pingIntervalMs: 5, idleTimeoutMs: 15 } });
  assert.equal(await closed, 'idle');
  host.close();
});

const rawSend = (link, type, stream, bytes) => { for (const f of chunkMessage(type, stream, bytes, link.maxChunk)) link.send(f); };
const getProjects = () => streamBody({ method: 'GET', path: '/projects', query: '', headers: {} }, new Uint8Array(0));

test('a request before the hello closes the link with beforeHello on its first frame', async () => {
  const host = new PairHost(seededStore(), { name: 'Host' });
  const [a, b] = loopbackPair();
  host.addLink(a, { access: 'edit', secret: SECRET });
  rawSend(b, 'request', 1, getProjects().subarray(0, 20));
  await until(() => a.closed, 'the link closed');
  assert.equal(a.closeCode, 'beforeHello');
  assert.equal(host.linkCount, 0);
  host.close();
});

test('a stalled outbox holds each stream until its response leaves, so a flood ends tooManyStreams', async () => {
  const host = new PairHost(seededStore(), { name: 'Host' });
  const [a, b] = loopbackPair();
  host.addLink(a, { access: 'edit', secret: SECRET });
  rawSend(b, 'hello', 0, jsonBytes({ v: PAIR.protocolVersion, name: 'Eve', secret: SECRET }));
  await until(() => host.guests.length === 1, 'the guest was welcomed');
  Object.defineProperty(a, 'bufferedAmount', { get: () => Infinity });
  a.drained = () => new Promise(() => {});
  const [guest] = host.guests;
  let answered = 0;   // responses handed to the stalled outbox
  guest.ep.sendBody = ((send) => (...args) => { answered += 1; return send(...args); })(guest.ep.sendBody.bind(guest.ep));
  for (let s = 1; s < 2 * PAIR.caps.maxStreams; s += 2) rawSend(b, 'request', s, getProjects());
  await until(() => answered === PAIR.caps.maxStreams, 'every request was answered');
  assert.equal(guest.inflight.size, PAIR.caps.maxStreams, 'answered but unsent, the streams stay open');
  assert.equal(a.closed, false);
  rawSend(b, 'request', 2 * PAIR.caps.maxStreams + 1, getProjects());
  await until(() => a.closed, 'the link closed');
  assert.equal(a.closeCode, 'tooManyStreams');
  host.close();
});

test('a pairing\'s connection keeps no fixed fetch timeout: the tunnel\'s silence clock alone ends a slow answer (§4)', async () => {
  const seen = [];
  const spy = (url, init) => { seen.push(init.signal); return Promise.resolve(new Response('{"projects":[]}', { status: 200 })); };
  await new ServerConnection('https://srv.example', { fetchImpl: spy, token: 't', kind: 'admin' }).listProjects().catch(() => {});
  await new ServerConnection('https://srv.example', { fetchImpl: spy, token: 't', kind: 'admin', timeoutMs: null }).listProjects().catch(() => {});
  assert.ok(seen[0] instanceof AbortSignal, 'a server request is bounded');
  assert.equal(seen.at(-1), undefined, 'a pairing request is not');
  const host = new PairSession({ connections: new ConnectionManager({}), name: 'Host' });
  await host.host({ entries: [] });
  const [a, b] = loopbackPair();
  host.addGuestLink(a, { secret: SECRET });
  const conns = new ConnectionManager({});
  const guest = new PairSession({ connections: conns, name: 'Ann' });
  const address = await guest.join(b, { secret: SECRET });
  assert.equal(conns.get(address).timeoutMs, null);
  guest.leave(); host.leave();
});
