// Slow links and given-up requests: a request times out only after silence, a late answer to a
// cancelled request is dropped with the link left up, and a host stops sending what was cancelled.
import { test } from 'node:test';
import assert from 'node:assert';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { loopbackPair } from '../../../js/net/pair/link.js';
import { PairHost } from '../../../js/net/pair/host/guests.js';
import { PairGuest } from '../../../js/net/pair/tunnel.js';
import { decodeFrame } from '../../../js/net/pair/frames.js';
import { chunkMessage, jsonBytes } from '../../../js/net/pair/endpoint.js';
import { ServerConnection } from '../../../js/net/serverConnection.js';
import { seededStore, streamBody, SECRET } from '../../helpers/pairRig.js';
import { flush, until } from '../../helpers/timers.js';

const tick = (ms = 5) => new Promise((r) => setTimeout(r, ms));

// The host's frames reach the guest `delayMs` apart, in order; `waiting` of them are still on their way.
const slowHost = (link, delayMs) => {
  const send = link.send.bind(link);
  const slow = { waiting: 0, sent: 0 };
  let chain = Promise.resolve();
  link.send = (bytes) => {
    const copy = bytes.slice();
    slow.waiting += 1;
    chain = chain.then(() => tick(delayMs)).then(() => { slow.waiting -= 1; if (!link.closed) { slow.sent += 1; send(copy); } });
  };
  return slow;
};
// Under the test's mocked clock: one frame's delay at a time while a frame is on its way, until `done()`.
// Answers the clock time that passed; no real time decides which of a frame and a timeout comes first.
const runSlow = async (t, slow, delayMs, done) => {
  let passed = 0;
  for (const end = Date.now() + 5000; !done();) {
    assert.ok(Date.now() < end, 'timed out');
    if (slow.waiting) { t.mock.timers.tick(delayMs); passed += delayMs; }
    await flush(2);
  }
  return passed;
};

const pairUp = async ({ maxChunk, timing }) => {
  const host = new PairHost(seededStore(), { name: 'Host' });
  const [a, b] = loopbackPair({ maxChunk });
  host.addLink(a, { access: 'edit', secret: SECRET, timing });
  const guest = new PairGuest(b, { name: 'Ann', clientId: 'c1', secret: SECRET, timing });
  await guest.open();
  const conn = new ServerConnection(guest.address, { fetchImpl: guest.fetchImpl, WebSocketImpl: guest.WebSocketImpl });
  await conn.handshake();
  return { host, guest, conn, a };
};

test('an answer that keeps arriving outlasts the request timeout', async (t) => {
  const { host, guest, conn, a } = await pairUp({ maxChunk: 40, timing: { requestTimeoutMs: 60 } });
  t.after(() => { conn.close(); guest.close(); host.close(); });
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const slow = slowHost(a, 15);
  let list = null;
  conn.listProjects().then((l) => { list = l; }, (e) => { list = e; });
  const passed = await runSlow(t, slow, 15, () => list !== null);
  assert.deepEqual(list.map((p) => p.id), ['p1', 'p2'], 'many frames, each well inside the timeout');
  assert.ok(passed > 60 * 3, `the whole far past it (${passed} ms)`);
});

test('a request that times out drops its late answer, and the link carries the next one', async (t) => {
  const { host, guest, conn, a } = await pairUp({ maxChunk: 40, timing: { requestTimeoutMs: 40 } });
  t.after(() => { conn.close(); guest.close(); host.close(); });
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const slow = slowHost(a, 60);
  const timedOut = assert.rejects(guest.fetchImpl(`${guest.address}/projects`, { headers: { authorization: `Bearer ${conn.token}` } }),
    (e) => e.name === 'TimeoutError');
  await until(() => slow.waiting > 0, 'the host\'s answer is on its slow way');
  t.mock.timers.tick(40);
  await timedOut;
  assert.equal(slow.sent, 0, 'the request gave up before any of its answer arrived');
  await runSlow(t, slow, 60, () => slow.waiting === 0);
  await flush();
  assert.ok(slow.sent > 1, 'the late frames did arrive');
  assert.equal(guest.closed, false, 'the late frames were dropped, not a badStream');
  a.send = Object.getPrototypeOf(a).send.bind(a);
  assert.deepEqual((await conn.listProjects()).map((p) => p.id), ['p1', 'p2']);
  assert.equal(guest.pendingCount, 0);
});

test('a cancel the host hears before sending ends the stream with one empty FIN frame', async (t) => {
  const host = new PairHost(seededStore(), { name: 'Host' });
  t.after(() => host.close());
  const [a, b] = loopbackPair({ maxChunk: 40 });
  host.addLink(a, { access: 'edit', secret: SECRET });
  const seen = [];
  b.onMessage((bytes) => { const f = decodeFrame(bytes); if (f.stream === 1) seen.push(f); });
  const raw = (type, stream, bytes) => { for (const f of chunkMessage(type, stream, bytes, b.maxChunk)) b.send(f); };
  raw('hello', 0, jsonBytes({ v: PAIR.protocolVersion, name: 'Eve', secret: SECRET }));
  await until(() => host.guests.length === 1, 'the guest was welcomed');
  let release;
  a.drained = () => new Promise((r) => { release = r; });
  Object.defineProperty(a, 'bufferedAmount', { configurable: true, get: () => Infinity });
  raw('request', 1, streamBody({ method: 'GET', path: '/projects', query: '', headers: {} }, new Uint8Array(0)));
  await until(() => release, 'the answer waits on the full buffer');
  raw('cancel', 1, new Uint8Array(0));
  await until(() => host.guests[0].inflight.get(1)?.cancelled, 'the host heard the cancel');
  Object.defineProperty(a, 'bufferedAmount', { configurable: true, get: () => 0 });
  release();
  await until(() => seen.length > 0, 'the stream was ended');
  await flush();
  assert.equal(seen.length, 1, 'nothing of the answer, only the stream closed');
  assert.equal(seen[0].fin, true);
  assert.equal(seen[0].payload.byteLength, 0);
  assert.equal(a.closed, false);
});
