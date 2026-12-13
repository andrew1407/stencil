// What a peer cannot do over the link itself (contracts/pair §4–§6, §8): a host's name with control characters, an
// answer no Response takes, a writer stalled on a full buffer, a second join over a waiting one, and an invite whose
// open clock or gathering outlives its use. The record, token, chat and stream caps are in hostGuards.test.js.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { loopbackPair } from '../../../js/net/pair/link.js';
import { PairGuest } from '../../../js/net/pair/tunnel.js';
import { chunkMessage, jsonBytes } from '../../../js/net/pair/endpoint.js';
import { decodeFrame } from '../../../js/net/pair/frames.js';
import { RtcLink } from '../../../js/net/pair/rtc/link.js';
import { createInvite, answerInvite } from '../../../js/net/pair/rtc/invite.js';
import { FakeRTCPeerConnection, live } from '../../helpers/fakeRtc.js';
import { streamBody, pairController as controller } from '../../helpers/pairRig.js';
import { until } from '../../helpers/timers.js';

const tick = (ms = 5) => new Promise((r) => setTimeout(r, ms));

// A hand-driven host end: the guest's hello is welcomed as `welcome` says, then `answer(stream, head)` once
// `asked(stream)` says that request arrived.
const rawHost = async (welcome = {}) => {
  const [a, b] = loopbackPair();
  const send = (type, stream, bytes) => { for (const f of chunkMessage(type, stream, bytes, a.maxChunk)) a.send(f); };
  const heard = new Set();   // 'hello', and each request's stream
  a.onMessage((bytes) => { const f = decodeFrame(bytes); heard.add(f.type === 'request' ? f.stream : f.type); });
  const guest = new PairGuest(b, { name: 'Ann' });
  const opened = guest.open();
  await until(() => heard.has('hello'), 'the guest said hello');
  send('welcome', 0, jsonBytes({ v: PAIR.protocolVersion, name: 'Host', linkId: 'abcd1234', access: 'edit', ...welcome }));
  await opened;
  return { guest, asked: (stream) => until(() => heard.has(stream), `request ${stream} arrived`),
    answer: (stream, head, body = new Uint8Array(0)) => send('response', stream, streamBody(head, body)) };
};

test('a host\'s name is shown without its control characters', async () => {
  const { guest } = await rawHost({ name: 'Stu\ndio\u0007\u001b[2J' });
  assert.equal(guest.welcome.name, 'Studio[2J');
  guest.close();
});

test('an answer no Response takes fails that one request instead of leaving it waiting', async () => {
  const { guest, asked, answer } = await rawHost();
  const first = guest.fetchImpl(`${guest.address}/projects`);
  await asked(1);
  answer(1, { status: 101, headers: {} });
  await assert.rejects(first, /malformed answer/);
  const second = guest.fetchImpl(`${guest.address}/projects`);
  await asked(3);
  answer(3, { status: 200, headers: { 'bad header name': 'x' } });
  await assert.rejects(second, /malformed answer/);
  assert.equal(guest.pendingCount, 0);
  assert.equal(guest.closed, false, 'the link goes on');
  guest.close();
});

test('a writer waiting on a full buffer leaves no close listener behind', async () => {
  const pc = new FakeRTCPeerConnection();
  const channel = pc.createDataChannel('stencil-pair');
  channel.readyState = 'open';
  const link = new RtcLink(pc, channel);
  const before = link.listenerCount;
  for (let i = 0; i < 20; i++) {
    channel.bufferedAmount = PAIR.rtc.bufferedHighBytes + 1;
    const waited = link.drained();
    channel.bufferedAmount = 0;
    channel.dispatchEvent(new Event('bufferedamountlow'));
    await waited;
  }
  assert.equal(link.listenerCount, before);
  link.close();
  // The connection closes once its channel has: a parting bye is not cut off.
  await until(() => live.size === 0, 'the peer connection closed');
});

test('a join waiting on its host holds the place: a second join is refused, and the first still lands', async (t) => {
  const host = controller('Host');
  const guest = controller('Ann');
  t.after(() => { host.dispose(); guest.dispose(); });
  const inv = await host.invite();
  const j = await guest.join(inv.code);
  await assert.rejects(guest.join((await host.invite()).code), /already pairing/);
  await assert.rejects(guest.host(), /already pairing/);
  await inv.accept(j.code);
  await j.joined;
  assert.equal(guest.state.status, 'joined');
  assert.equal(guest.active, true, 'the controller owns the link the host answered');
  guest.leave();
  assert.equal(guest.active, false);
  await until(() => host.state.peers.length === 0, 'the host saw its guest leave');
});

test('an invite answered after helloTimeoutMs still opens: its open clock starts with the answer', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const invite = await createInvite({ name: 'Host', RTCPeerConnectionImpl: FakeRTCPeerConnection });
  t.mock.timers.tick(PAIR.timing.helloTimeoutMs + 1);
  const answer = await answerInvite(invite.code, { name: 'Ann', RTCPeerConnectionImpl: FakeRTCPeerConnection });
  const { link } = await invite.accept(answer.code);
  assert.equal(link.closed, false);
  link.close();
  (await answer.link).close();
});

test('a leave while an invite gathers closes its offer instead of keeping it for the TTL', async (t) => {
  const host = controller('Host');
  t.after(() => host.dispose());
  await host.host();
  const making = host.invite();
  host.leave();
  await assert.rejects(making, /the pairing ended/);
  assert.equal(live.size, 0);
});
