// What a pairing takes is given back on every way out (contracts/pair §4, §8): a host that cannot start, an
// invite cancelled while its answer opens, a join ended by a DOMException or a leave mid-handshake, a frame
// the link refuses, a listener that throws, and a host closed while it shares its chat.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { FakeRTCPeerConnection, live } from '../../helpers/fakeRtc.js';
import { loopbackPair } from '../../../js/net/pair/link.js';
import { PairSession, endCodeOf } from '../../../js/net/pair/session.js';
import { PairController } from '../../../js/net/pair/controller.js';
import { PairHost } from '../../../js/net/pair/host/guests.js';
import { PairGuest } from '../../../js/net/pair/tunnel.js';
import { PairEndpoint } from '../../../js/net/pair/endpoint.js';
import { startOffer, answerOffer } from '../../../js/net/pair/rtc/link.js';
import { decodeCode, encodeCode } from '../../../js/net/pair/rtc/codes.js';
import { ConnectionManager } from '../../../js/net/connectionManager.js';
import { ServerConnection } from '../../../js/net/serverConnection.js';
import { seededStore, SECRET, STORE } from '../../helpers/pairRig.js';
import { flush, timerLedger, until } from '../../helpers/timers.js';

class RefusesOnce extends ConnectionManager {
  refuse = true;
  adopt(conn) { if (this.refuse) { this.refuse = false; throw new Error('no room'); } return super.adopt(conn); }
}

test('a host that cannot start gives back its links and timers, and the next host starts', async (t) => {
  const ledger = timerLedger(t);
  const connections = new RefusesOnce();
  const session = new PairSession({ connections, name: 'Host' });
  await assert.rejects(session.host(), /no room/);
  assert.deepEqual([session.status, session.active], ['ended', false]);
  assert.ok(ledger.started > 0, 'the host did arm its timers');
  await ledger.settled('both loopback endpoints\' pings and the hello timer are gone');
  const ctl = new PairController({ connections: new RefusesOnce(), activeProjectId: null, storage: { store: STORE } }, { name: () => 'Host' });
  await assert.rejects(ctl.host(), /no room/);
  assert.equal((await ctl.host()).status, 'hosting', 'a failed host holds no place');
  ctl.dispose();
});

// The answer is applied, but no channel ever opens: an accept stays pending until something settles it.
class NeverOpens extends FakeRTCPeerConnection {
  async setRemoteDescription(d) { if (d.type === 'offer') return super.setRemoteDescription(d); }
}

test('a cancel settles a pending accept at once, though a closing peer connection fires no event', async (t) => {
  const ledger = timerLedger(t);
  const RTC = { RTCPeerConnectionImpl: NeverOpens };
  const offer = await startOffer(RTC);
  const answer = await answerOffer(offer.sdp, RTC);
  const accepted = offer.accept(answer.sdp);
  await until(() => ledger.held.length === 2, 'the accept waits under its own open timer, beside the answer\'s');
  offer.cancel();
  answer.cancel();
  await assert.rejects(accepted, /cancelled/);
  await assert.rejects(answer.link, /cancelled/);
  await ledger.settled('no open timer waits out helloTimeoutMs');
  assert.equal(live.size, 0);
});

test('an invite cancelled while its answer opens is given up once', async (t) => {
  const ledger = timerLedger(t);
  const host = new PairController({ connections: new ConnectionManager(), activeProjectId: null, storage: { store: STORE } }, { RTCPeerConnectionImpl: NeverOpens, name: () => 'Host' });
  t.after(() => host.dispose());
  const inv = await host.invite();
  const answer = await answerOffer((await decodeCode('offer', inv.code)).sdp, { RTCPeerConnectionImpl: NeverOpens });
  const code = await encodeCode('answer', { sdp: answer.sdp, name: 'Ann' });
  const waiting = ledger.held.length;
  const accepted = inv.accept(code);
  await until(() => ledger.held.length > waiting, 'the accept waits under its open timer');
  let changes = 0;
  host.onChange(() => { changes += 1; });
  inv.cancel();
  await assert.rejects(accepted, /cancelled/);
  await flush();
  assert.equal(changes, 1, 'the cancel told once, the failed accept nothing more');
  assert.equal(host.inviteRoom, PAIR.caps.maxGuests);
  answer.cancel();
});

// A raw host that welcomes, so the join reaches its handshake.
const welcomingHost = () => {
  const host = new PairHost(seededStore(), { name: 'Host' });
  const [a, b] = loopbackPair();
  host.addLink(a, { secret: SECRET });
  return { host, link: b };
};

test('a DOMException ending a join leaves linkLost, never its numeric code', async (t) => {
  const handshake = ServerConnection.prototype.handshake;
  ServerConnection.prototype.handshake = async () => { throw new DOMException('The pairing request timed out', 'TimeoutError'); };
  t.after(() => { ServerConnection.prototype.handshake = handshake; });
  const { host, link } = welcomingHost();
  const session = new PairSession({ connections: new ConnectionManager(), name: 'Ann' });
  await assert.rejects(session.join(link, { secret: SECRET }), (e) => e.name === 'TimeoutError');
  assert.deepEqual([session.status, session.endCode], ['ended', 'linkLost']);
  assert.equal(endCodeOf(new DOMException('x', 'TimeoutError')), 'linkLost');
  assert.equal(endCodeOf({ code: 'removed' }), 'removed');
  host.close();
});

test('a controller\'s join ended by a DOMException rejects with linkLost, the exception left as it was', async (t) => {
  const handshake = ServerConnection.prototype.handshake;
  t.after(() => { ServerConnection.prototype.handshake = handshake; });
  const app = () => ({ connections: new ConnectionManager(), activeProjectId: null, storage: { store: STORE } });
  const host = new PairController(app(), { RTCPeerConnectionImpl: FakeRTCPeerConnection, name: () => 'Host' });
  const guest = new PairController(app(), { RTCPeerConnectionImpl: FakeRTCPeerConnection, name: () => 'Ann' });
  t.after(() => { host.dispose(); guest.dispose(); });
  const inv = await host.invite();
  const timedOut = new DOMException('The pairing request timed out', 'TimeoutError');
  ServerConnection.prototype.handshake = async () => { throw timedOut; };
  const j = await guest.join(inv.code);
  await inv.accept(j.code);
  await assert.rejects(j.joined, (e) => e.code === 'linkLost' && /timed out/.test(e.message));
  assert.equal(timedOut.code, 23, 'a DOMException is never written to');
  assert.equal(guest.state.endCode, 'linkLost');
});

test('a leave during the join\'s handshake rejects the join instead of reading as one that worked', async (t) => {
  const handshake = ServerConnection.prototype.handshake;
  t.after(() => { ServerConnection.prototype.handshake = handshake; });
  const { host, link } = welcomingHost();
  const session = new PairSession({ connections: new ConnectionManager(), name: 'Ann' });
  ServerConnection.prototype.handshake = async function () { session.leave(); return this; };
  await assert.rejects(session.join(link, { secret: SECRET }), (e) => e.code === 'leaving');
  host.close();
});

test('a frame the link refuses ends the link linkLost: no stream is left half sent', async () => {
  const [a] = loopbackPair({ maxChunk: 64 });
  let closed = '';
  const ep = new PairEndpoint(a, { role: 'host', onMessage() {}, onClose: (code) => { closed = code; } });
  let sends = 0;
  const send = a.send.bind(a);
  a.send = (bytes) => { if (++sends === 2) throw new Error('refused'); send(bytes); };
  await assert.rejects(ep.sendBody('response', 1, { status: 200, headers: {} }, new Uint8Array(500)), (e) => e.code === 'linkLost');
  assert.equal(closed, 'linkLost');
});

test('a host whose change listener throws keeps its guest and leaves no unhandled rejection', async (t) => {
  const unhandled = [];
  const on = (e) => unhandled.push(e);
  process.on('unhandledRejection', on);
  t.after(() => process.off('unhandledRejection', on));
  const host = new PairHost(seededStore(), { name: 'Host', onChange: () => { throw new Error('listener'); } });
  const [a, b] = loopbackPair();
  host.addLink(a, { secret: SECRET });
  const guest = new PairGuest(b, { name: 'Ann', secret: SECRET });
  await guest.open();
  await until(() => host.guests.length === 1, 'the host welcomed its guest');
  await flush();
  assert.deepEqual([unhandled.length, host.guests.length, guest.closed], [0, 1, false]);
  guest.close();
  host.close();
});

test('a host closed while it shares its chat stops sharing and serves no picture of it', () => {
  const host = new PairHost(seededStore(), { name: 'Host' });
  host.chat.share([{ id: 1, role: 'user', text: 'hi', by: 'Ann' }]);
  const id = host.chat.image('image/png', new Uint8Array(8));
  host.chat.entry({ id: 2, role: 'user', text: 'pic', images: [{ id, type: 'image/png' }] });
  host.close();
  assert.deepEqual([host.chat.shared, host.chat.picture(id)], [false, null]);
});
