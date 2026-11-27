// The WebRTC body when it goes wrong, over the fake RTCPeerConnection: a connection that fails gives up
// at once (its peer at the open timeout), every peer connection and timer released, the
// channel or the connection dying mid-request ends the pairing without a hang, and an expired
// invite refuses a real answer.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { FakeRTCPeerConnection, live } from '../../helpers/fakeRtc.js';
import { startOffer, answerOffer } from '../../../js/net/pair/rtc/link.js';
import { createInvite, answerInvite } from '../../../js/net/pair/rtc/invite.js';
import { PairController } from '../../../js/net/pair/controller.js';
import { PairSession } from '../../../js/net/pair/session.js';
import { ConnectionManager } from '../../../js/net/connectionManager.js';
import { seededStore } from '../../helpers/pairRig.js';

const RTC = { RTCPeerConnectionImpl: FakeRTCPeerConnection };

// ICE fails: the answer is applied, the state goes `failed`, and no channel ever opens.
class NeverConnects extends FakeRTCPeerConnection {
  async setRemoteDescription(d) {
    if (d.type === 'offer') return super.setRemoteDescription(d);
    queueMicrotask(() => { this.connectionState = 'failed'; this.dispatchEvent(new Event('connectionstatechange')); });
  }
}
// As a browser's: a closed peer connection takes no description.
class ClosedRefuses extends FakeRTCPeerConnection {
  async setRemoteDescription(d) {
    if (this.connectionState === 'closed') throw new DOMException('the connection is closed', 'InvalidStateError');
    return super.setRemoteDescription(d);
  }
}

const STORE = { get: () => null, getMeta: () => null, upsert: () => {}, list: () => [] };
const controller = (name, Impl = FakeRTCPeerConnection) => new PairController(
  { connections: new ConnectionManager(), activeProjectId: null, storage: { store: STORE } }, { RTCPeerConnectionImpl: Impl, name: () => name });
const tick = (ms = 5) => new Promise((r) => setTimeout(r, ms));
const flush = async () => { for (let i = 0; i < 30; i++) await new Promise((r) => setImmediate(r)); };
const until = async (ok, ms = 2000) => {
  for (const end = Date.now() + ms; !ok() && Date.now() < end;) await tick();
  assert.ok(ok(), 'timed out');
};
const timers = () => process.getActiveResourcesInfo().filter((r) => r === 'Timeout').length;

test('a connection that fails: the side that saw it gives up at once, its peer at the open timeout, and both release everything', async () => {
  await tick(20);
  const before = timers();
  const RTC = { RTCPeerConnectionImpl: NeverConnects, openTimeoutMs: 40 };
  const offer = await startOffer(RTC);
  const answer = await answerOffer(offer.sdp, RTC);
  await Promise.all([
    assert.rejects(offer.accept(answer.sdp), /the connection failed/),
    assert.rejects(answer.link, /did not connect in time/),
  ]);
  assert.equal(live.size, 0, 'both peer connections closed');
  await tick(10);
  assert.equal(timers(), before, 'no open or gather timer is left');
});

test('a join whose connection never opens: joined rejects saying why, the spent invite frees its place, both may pair again', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const host = controller('Host', NeverConnects);
  const guest = controller('Ann', NeverConnects);
  t.after(() => { host.dispose(); guest.dispose(); });
  const inv = await host.invite();
  const room = host.inviteRoom;
  const j = await guest.join(inv.code);
  const accepted = inv.accept(j.code);
  accepted.catch(() => {});
  await flush();
  await assert.rejects(accepted, /the connection failed/, 'the host gives up as ICE fails, not at the timeout');
  t.mock.timers.tick(PAIR.timing.helloTimeoutMs);
  await assert.rejects(j.joined, (e) => /did not connect in time/.test(e.message) && e.code === 'linkLost');
  await flush();
  assert.equal(inv.spent, true);
  assert.equal(host.inviteRoom, room + 1, 'the failed invite gave its place back');
  assert.deepEqual(host.state.peers, []);
  assert.equal(host.state.status, 'hosting');
  assert.equal(guest.active, false, 'the guest is free to join again');
  assert.deepEqual([guest.state.status, guest.state.endCode], ['ended', 'linkLost']);
  assert.equal(guest.verification, '', 'no stale verification code');
  assert.equal(live.size, 0, 'every peer connection closed');
});

// A host and a guest paired over the fake WebRTC link, the host's link and the guest's connection out.
const rtcPairing = async () => {
  const RTC = { RTCPeerConnectionImpl: FakeRTCPeerConnection };
  const host = new PairSession({ connections: new ConnectionManager(), name: 'Host' });
  const store = seededStore();
  await host.host({ entries: store.ids.map((id) => ({ record: store.get(id).project, layout: store.get(id).layout })) });
  const invite = await createInvite({ name: 'Host', ...RTC });
  const answer = await answerInvite(invite.code, { name: 'Ann', ...RTC });
  const accepted = invite.accept(answer.code).then(({ link }) => { host.addGuestLink(link, { access: 'edit', secret: invite.secret }); return link; });
  const conns = new ConnectionManager();
  const guest = new PairSession({ connections: conns, name: 'Ann' });
  await guest.join(await answer.link, { secret: answer.secret });
  const hostLink = await accepted;
  const guestPc = [...live].find((pc) => pc.remote);
  return { host, guest, conn: conns.get(guest.address), conns, hostLink, guestPc };
};

const inFlight = async (p) => {
  let settled = false;
  p.then(() => { settled = true; }, () => { settled = true; });
  await tick(20);
  assert.equal(settled, false, 'the request is in flight');
};

const endsCleanly = async ({ host, guest, conns }) => {
  assert.equal(guest.status, 'ended');
  assert.equal(guest.endCode, 'linkLost');
  assert.equal(conns.urls.length, 0);
  await until(() => host.peers.length === 0);
  assert.equal(host.status, 'hosting', 'the host keeps hosting');
  assert.equal(live.size, 0, 'both peer connections closed');
  host.leave();
};

test('the data channel closing mid-request rejects the request at once and ends the pairing', async () => {
  const p = await rtcPairing();
  p.hostLink.deliver = () => {};   // the host hears nothing more
  const req = p.conn.listProjects();
  await inFlight(req);
  p.guestPc.channel.close();
  await assert.rejects(req, (e) => e.code === 'linkLost');
  await endsCleanly(p);
});

test('the connection failing mid-request rejects the request and ends the pairing', async () => {
  const p = await rtcPairing();
  p.hostLink.deliver = () => {};
  const req = p.conn.listProjects();
  await inFlight(req);
  p.guestPc.connectionState = 'failed';
  p.guestPc.dispatchEvent(new Event('connectionstatechange'));
  await assert.rejects(req, (e) => e.code === 'linkLost');
  await endsCleanly(p);
});

test('a real answer arriving after the invite expired is refused and lets no one in', async (t) => {
  const host = controller('Host', ClosedRefuses);
  t.after(() => host.dispose());
  host.inviteTtl = 20;
  const inv = await host.invite();
  await until(() => inv.expired);
  const late = await answerInvite(inv.code, { name: 'Ann', RTCPeerConnectionImpl: ClosedRefuses });
  await assert.rejects(inv.accept(late.code));
  late.cancel();
  await tick(10);
  assert.deepEqual(host.state.peers, []);
  assert.equal(host.inviteRoom, PAIR.caps.maxGuests);
  assert.equal(live.size, 0);
});

test('a second answer to a spent invite is refused and leaves the guest it let in paired', async (t) => {
  const host = controller('Host');
  const guest = controller('Ann');
  t.after(() => { host.dispose(); guest.dispose(); });
  const inv = await host.invite();
  const j = await guest.join(inv.code);
  await inv.accept(j.code);
  await j.joined;
  await until(() => host.state.peers.length === 1);
  for (const again of [j.code, 'STENCIL-ANSWER-1:garbage']) await assert.rejects(inv.accept(again));
  await tick(20);
  assert.equal(host.state.peers.length, 1, 'the first guest stays');
  assert.equal(guest.state.status, 'joined');
});

// Counts every channel listener the link's opening adds and takes back.
class CountsListeners extends FakeRTCPeerConnection {
  static held = new Set();
  createDataChannel(label) {
    const ch = super.createDataChannel(label);
    const add = ch.addEventListener.bind(ch), remove = ch.removeEventListener.bind(ch);
    ch.addEventListener = (t, cb, o) => { if (t === 'open' || t === 'close') CountsListeners.held.add(cb); add(t, cb, o); };
    ch.removeEventListener = (t, cb, o) => { CountsListeners.held.delete(cb); remove(t, cb, o); };
    return ch;
  }
}

test('an opened link keeps none of its opening\'s listeners: only the link\'s own close watch is left', async () => {
  const offer = await startOffer({ RTCPeerConnectionImpl: CountsListeners });
  const answer = await answerOffer(offer.sdp, { RTCPeerConnectionImpl: FakeRTCPeerConnection });
  const link = await offer.accept(answer.sdp);
  assert.equal(CountsListeners.held.size, 1, 'the link\'s close watch alone');
  link.close();
  (await answer.link).close();
  await new Promise((r) => setTimeout(r, 5));
});

test('an invite or an answer whose code cannot be made closes the peer connection it opened', async () => {
  const before = live.size;
  const invite = await createInvite({ name: 'Host', ...RTC });
  const had = globalThis.CompressionStream;
  globalThis.CompressionStream = undefined;
  try {
    await assert.rejects(createInvite({ name: 'Host', ...RTC }));
    await assert.rejects(answerInvite(invite.code, { name: 'Ann', ...RTC }));
  } finally { globalThis.CompressionStream = had; }
  invite.cancel();
  assert.equal(live.size, before, 'no peer connection left open');
});
