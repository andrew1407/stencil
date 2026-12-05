// What a host holds for its guests (contracts/pair §4, §6c, §8): all guests' unfinished requests share one
// caps.maxGuestBytes, the link holding the most closing past it; a guest that reads too slowly for what waits
// is closed `idle`; one guest's chat messages wait at most caps.maxChatPendingPerGuest; invites never pass maxGuests.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { FakeRTCPeerConnection } from '../../helpers/fakeRtc.js';
import { loopbackPair, PairLink } from '../../../js/net/pair/link.js';
import { PairHost } from '../../../js/net/pair/host/guests.js';
import { PairGuest } from '../../../js/net/pair/tunnel.js';
import { PairController } from '../../../js/net/pair/controller.js';
import { PairSession } from '../../../js/net/pair/session.js';
import { CodeInvites } from '../../../js/net/pair/rtc/codeInvites.js';
import { ConnectionManager } from '../../../js/net/connectionManager.js';
import { decodeFrame, encodeFrame } from '../../../js/net/pair/frames.js';
import { chunkMessage, jsonBytes, streamParts } from '../../../js/net/pair/endpoint.js';
import { seededStore } from '../../helpers/pairRig.js';

const SECRET = 'AQEBAQEBAQEBAQEBAQEBAQ';
const tick = (ms = 5) => new Promise((r) => setTimeout(r, ms));
const HEAD = { method: 'PUT', path: '/projects/p1', query: '', headers: {} };
const LEAD = streamParts(HEAD)[0].byteLength;   // the u32 and the head: what a request holds before its body

// A raw guest let in by `host`: its end of the link, and the code that link closed with.
const rawGuest = async (host, opts) => {
  const [a, b] = loopbackPair();
  host.addLink(a, { secret: SECRET, access: 'edit', ...opts });
  const seen = { closed: '' };
  b.onClose((code) => { seen.closed = code; });
  const welcomed = new Promise((r) => b.onMessage((bytes) => { if (decodeFrame(bytes).type === 'welcome') r(); }));
  for (const f of chunkMessage('hello', 0, jsonBytes({ v: 1, name: 'G', secret: SECRET }), b.maxChunk)) b.send(f);
  await welcomed;
  return { link: b, seen };
};
// One unfinished request of `n` body bytes, in one frame: it holds LEAD + n.
const partial = (link, stream, n) => {
  const [lead, body] = streamParts(HEAD, new Uint8Array(n));
  const payload = new Uint8Array(lead.byteLength + n);
  payload.set(lead);
  payload.set(body, lead.byteLength);
  link.send(encodeFrame({ type: 'request', stream, fin: false, payload }));
};

test('all guests\' unfinished requests share caps.maxGuestBytes: the link holding the most closes, the others go on', async () => {
  const caps = { maxGuestBytes: 1000 };
  const host = new PairHost(seededStore(), { name: 'Host' });
  const big = await rawGuest(host, { caps });
  const small = await rawGuest(host, { caps });
  partial(big.link, 1, 500);
  await tick();
  partial(small.link, 1, 1000 - 2 * LEAD - 500 + 1);
  await tick();
  assert.equal(big.seen.closed, 'bodyTooLarge', 'the bigger holder goes, though another link crossed the cap');
  assert.equal(small.seen.closed, '');
  assert.equal(host.heldBytes, 1000 - LEAD - 500 + 1, 'the closed link gave back all it held');
  host.close();
});

test('on a tie the link that crossed the cap closes; the host\'s own guest is never counted', async () => {
  const caps = { maxGuestBytes: 2 * (LEAD + 100) - 1 };
  const host = new PairHost(seededStore(), { name: 'Host' });
  const own = await rawGuest(host, { own: true, secret: '', caps });
  const first = await rawGuest(host, { caps });
  const second = await rawGuest(host, { caps });
  partial(own.link, 1, 5000);
  partial(first.link, 1, 100);
  await tick();
  partial(second.link, 1, 100);
  await tick();
  assert.deepEqual([own.seen.closed, first.seen.closed, second.seen.closed], ['', '', 'bodyTooLarge']);
  assert.equal(host.heldBytes, LEAD + 100);
  host.close();
  assert.equal(host.heldBytes, 0, 'every link closed gives its bytes back');
});

// A link whose reader stopped: nothing leaves, so everything sent to it waits.
class Stalled extends PairLink {
  constructor() { super({ maxChunk: PAIR.chunk.loopback, kind: 'loopback' }); }
  get bufferedAmount() { return Infinity; }
  drained() { return new Promise(() => {}); }
  send() {}
}
const helloInto = (link, secret) => link.deliver(encodeFrame({ type: 'hello', payload: jsonBytes({ v: 1, name: 'G', ...(secret ? { secret } : {}) }) }));

test('a guest that reads too slowly for what waits for it is closed idle; the host\'s own guest is not', async () => {
  const caps = { maxGuestBytes: 3000 };
  const host = new PairHost(seededStore(), { name: 'Host' });
  const slow = new Stalled(), own = new Stalled();
  host.addLink(slow, { secret: SECRET, caps });
  host.addLink(own, { own: true, caps });
  helloInto(slow, SECRET);
  helloInto(own, '');
  await tick();
  for (let i = 0; i < 5 && !slow.closed; i++) host.store.create({ name: 'n'.repeat(1000) });
  assert.equal(slow.closeCode, 'idle');
  assert.equal(own.closed, false);
  host.close();
});

test('one guest\'s chat messages wait at most caps.maxChatPendingPerGuest; another guest still has room', async () => {
  const posts = [];
  const host = new PairHost(seededStore(), { name: 'Host', onChat: (p) => posts.push(p) });
  const poster = async () => {
    const [a, b] = loopbackPair();
    host.addLink(a, { access: 'view', secret: SECRET });
    const guest = new PairGuest(b, { name: 'G', secret: SECRET });
    await guest.open();
    const call = (path, init = {}) => guest.fetchImpl(guest.address + path, init);
    const token = (await (await call('/auth/token', { method: 'POST' })).json()).token;
    return { guest, post: async (text) => (await call('/pair/chat', { method: 'POST', headers: { authorization: `Bearer ${token}` }, body: JSON.stringify({ text }) })).status };
  };
  const ann = await poster(), bob = await poster();
  host.chat.share([]);
  const mine = [];
  for (let i = 0; i <= PAIR.caps.maxChatPendingPerGuest; i++) mine.push(await ann.post(`q${i}`));
  assert.deepEqual(mine, [...Array(PAIR.caps.maxChatPendingPerGuest).fill(202), 429]);
  assert.equal(await bob.post('mine'), 202, 'the pool still has room');
  posts[0].done();
  assert.equal(await ann.post('again'), 202, 'an answered one frees its sender\'s place');
  ann.guest.close(); bob.guest.close(); host.close();
});

const STORE = { get: () => null, getMeta: () => null, upsert: () => {}, list: () => [] };
const controller = (Impl = FakeRTCPeerConnection) => new PairController({ connections: new ConnectionManager(), activeProjectId: null, storage: { store: STORE } },
  { RTCPeerConnectionImpl: Impl, name: () => 'Host' });

test('invites made at once never pass caps.maxGuests: each holds its place while it gathers', async (t) => {
  const host = controller();
  t.after(() => host.dispose());
  const all = await Promise.allSettled(Array.from({ length: PAIR.caps.maxGuests + 2 }, () => host.invite()));
  const made = all.filter((r) => r.status === 'fulfilled').map((r) => r.value);
  assert.equal(made.length, PAIR.caps.maxGuests);
  assert.ok(all.filter((r) => r.status === 'rejected').every((r) => /up to/.test(r.reason.message)));
  assert.equal(host.inviteRoom, 0);
  for (const inv of made) inv.cancel();
  assert.equal(host.inviteRoom, PAIR.caps.maxGuests);
});

class NoOffer extends FakeRTCPeerConnection { async createOffer() { throw new Error('no offer'); } }

test('an invite whose offer cannot be made gives its place back', async (t) => {
  const host = controller(NoOffer);
  t.after(() => host.dispose());
  await assert.rejects(host.invite(), /no offer/);
  assert.equal(host.inviteRoom, PAIR.caps.maxGuests);
});

test('an answered link still awaiting its hello holds an invite\'s place', async () => {
  const session = new PairSession({ connections: new ConnectionManager(), name: 'Host' });
  await session.host();
  const [a] = loopbackPair();
  session.addGuestLink(a, { secret: SECRET });
  assert.deepEqual([session.guestLinks, session.peers.length], [1, 0]);
  const invites = new CodeInvites({ hosting: () => true, guestLinks: () => session.guestLinks, make: async () => ({}), admit() {}, changed() {} });
  assert.equal(invites.room, PAIR.caps.maxGuests - 1);
  session.leave();
});
