// What a link does under load (contracts/pair §3–§4): a sender gives each waiting lane one frame in turn,
// a viewer's write is answered with none of its body kept, a guest's unfinished requests are bounded, a
// ping adds no second pong, a writer that stalls is closed, and a `*Chars` cap counts code points.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { PairLink, loopbackPair } from '../../../js/net/pair/link.js';
import { PairEndpoint } from '../../../js/net/pair/endpoint.js';
import { Reassembler, decodeFrame } from '../../../js/net/pair/frames.js';
import { chunkMessage, jsonBytes } from '../../../js/net/pair/endpoint.js';
import { cleanName, cutChars, charCount } from '../../../js/net/pair/deviceName.js';
import { viewerMay } from '../../../js/net/pair/host/responder.js';
import { streamBody } from '../../helpers/pairRig.js';
import { flush, until } from '../../helpers/timers.js';

// A link whose far end is this suite: what the endpoint sends is kept, and its buffer can be held full.
class HandLink extends PairLink {
  sent = []; stalled = false;
  constructor(maxChunk = 64) { super({ maxChunk, kind: 'loopback' }); }
  get bufferedAmount() { return this.stalled ? Number.MAX_SAFE_INTEGER : 0; }
  drained() { return new Promise((r) => setTimeout(r, 1)); }
  send(bytes) { this.sent.push(decodeFrame(bytes)); }
  close(code = 'leaving') { this.ended(code); }
}
const endpoint = (link, role = 'host', extra = {}) => new PairEndpoint(link, { role, onMessage: () => {}, ...extra });
const feed = (link, type, stream, bytes = new Uint8Array(0)) => { for (const f of chunkMessage(type, stream, bytes, 65536)) link.deliver(f); };

test('a long answer does not hold back an event or a short answer: each lane gets a frame in turn', async () => {
  const link = new HandLink(64);
  const ep = endpoint(link);
  const order = [];
  const long = ep.sendBody('response', 1, { status: 200, headers: {} }, new Uint8Array(1000)).then(() => order.push('long'));
  ep.sendJson('event', 2, { type: 'a' }).then(() => order.push('event a'));
  ep.sendJson('event', 4, { type: 'b' }).then(() => order.push('event b'));
  ep.sendBody('response', 3, { status: 204, headers: {} }).then(() => order.push('short'));
  await long;
  await until(() => order.length === 4, 'all four left');
  assert.deepEqual(order, ['event a', 'short', 'event b', 'long'], 'the shared lane keeps its order; the long body ends last');
  const of = (stream) => link.sent.filter((f) => f.stream === stream);
  assert.ok(of(1).length > 10 && of(1).at(-1).fin && of(1).slice(0, -1).every((f) => !f.fin), 'its own frames stay in order, FIN last');
  assert.ok(link.sent.findIndex((f) => f.stream === 4) < link.sent.lastIndexOf(of(1).at(-1)));
  ep.close();
});

test('a cancel rides its request\'s lane: it never overtakes the request\'s own frames', async () => {
  const link = new HandLink(64);
  const ep = endpoint(link, 'guest');
  ep.sendBody('request', 1, { method: 'PUT', path: '/projects/p1', query: '', headers: {} }, new Uint8Array(500)).catch(() => {});
  ep.cancel(1).catch(() => {});
  ep.sendJson('hello', 0, { v: 1 }).catch(() => {});
  await until(() => link.sent.some((f) => f.type === 'cancel'), 'the cancel left');
  const mine = link.sent.filter((f) => f.stream === 1);
  assert.equal(mine.at(-1).type, 'cancel');
  assert.ok(mine.slice(0, -1).every((f) => f.type === 'request') && mine.at(-2).fin);
  ep.close();
});

const putOf = (bytes) => streamBody({ method: 'PUT', path: '/projects/p1', query: '', headers: {} }, new Uint8Array(bytes));

test('a body the host does not want is dropped as it arrives; the request still ends, to be answered', () => {
  const viewer = new Reassembler({ role: 'host', wanted: viewerMay, caps: { maxGuestBytes: 1000 } });
  let out = null;
  for (const f of chunkMessage('request', 1, putOf(200_000), 16384)) out = viewer.push(f) ?? out;
  assert.equal(out.head.method, 'PUT');
  assert.equal(out.body.byteLength, 0, 'none of its body was kept, so not even a 1000-byte bound was reached');
  assert.equal(out.dropped, true, 'and it says so: made an editor before FIN, it is still answered 403');
  const reads = new Reassembler({ role: 'host', wanted: viewerMay });
  const get = reads.push(chunkMessage('request', 1, streamBody({ method: 'POST', path: '/pair/chat', query: '', headers: {} }, jsonBytes({ text: 'hi' })), 16384)[0]);
  assert.equal(get.body.byteLength, 13, 'what a viewer may ask keeps its body');
});

test('one guest\'s unfinished requests hold at most the bound together', () => {
  const r = new Reassembler({ role: 'host', caps: { maxGuestBytes: 5000 } });
  const frames = (stream) => chunkMessage('request', stream, putOf(6000), 2048);
  const a = frames(1), b = frames(3);
  r.push(a[0]); r.push(b[0]);
  assert.throws(() => { r.push(a[1]); r.push(b[1]); r.push(a[2]); }, (e) => e.code === 'bodyTooLarge');
  const whole = new Reassembler({ role: 'host', caps: { maxGuestBytes: 5000 } });
  let done = 0;
  for (let i = 0; i < 20; i++) for (const f of chunkMessage('request', 2 * i + 1, putOf(3000), 2048)) if (whole.push(f)) done += 1;
  assert.equal(done, 20, 'a finished request gives its bytes back, so twenty in a row all fit');
});

test('a peer that stops reading gets one pong queued, and is closed once nothing has left for idleTimeoutMs', async (t) => {
  t.mock.timers.enable({ apis: ['setInterval', 'Date'] });
  const link = new HandLink();
  let closed = '';
  const ep = endpoint(link, 'host', { onClose: (code) => { closed = code; } });
  link.stalled = true;
  for (let i = 0; i < 50; i++) feed(link, 'ping', 0);
  ep.sendJson('event', 2, { type: 'x' }).catch(() => {});
  for (let at = 0; at < PAIR.timing.idleTimeoutMs && !closed; at += PAIR.timing.pingIntervalMs) {
    feed(link, 'ping', 0);   // it still talks, so it is never idle by what it sends
    t.mock.timers.tick(PAIR.timing.pingIntervalMs);
  }
  assert.equal(closed, '', 'not yet: frames have waited less than idleTimeoutMs');
  feed(link, 'ping', 0);
  t.mock.timers.tick(PAIR.timing.pingIntervalMs);
  assert.equal(closed, 'idle');
  assert.equal(ep.closed, true);
});

test('pings answered while the link drains leave exactly one pong behind', async () => {
  const link = new HandLink();
  const ep = endpoint(link);
  link.stalled = true;
  for (let i = 0; i < 20; i++) feed(link, 'ping', 0);
  await flush();   // the pong is waiting on the full buffer
  assert.deepEqual(link.sent, []);
  link.stalled = false;
  // Every waiting frame leaves in the one turn the buffer drains in: a second pong would be beside the first.
  await until(() => link.sent.length > 0, 'the pong left');
  await flush();
  assert.equal(link.sent.filter((f) => f.type === 'pong').length, 1);
  ep.close();
});

test('a cap in characters counts code points', () => {
  assert.equal(charCount('a😀b'), 3);
  assert.equal(cutChars('😀😀😀', 2), '😀😀');
  assert.equal(cleanName('😀'.repeat(PAIR.caps.maxNameChars + 5)), '😀'.repeat(PAIR.caps.maxNameChars), 'never half a pair');
});

// The loopback link drains on the microtask queue: a sender waiting on drained() resumes before any
// timer, never on the base link's 10 ms poll.
test('a loopback drained() resolves once its queue is empty, before any timer fires', async () => {
  const [a, b] = loopbackPair();
  const got = [];
  b.onMessage((bytes) => got.push(bytes.byteLength));
  a.send(new Uint8Array(8));
  a.send(new Uint8Array(4));
  assert.equal(a.bufferedAmount, 12);
  let timerFired = false;
  const timer = setTimeout(() => { timerFired = true; }, 0);
  await a.drained();
  clearTimeout(timer);
  assert.equal(timerFired, false);
  assert.equal(a.bufferedAmount, 0);
  assert.deepEqual(got, [8, 4]);
});
