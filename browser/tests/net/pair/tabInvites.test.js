// A host's invite to another tab (net/pair/rtc/tabInvites.js, contract §8): Cancel pressed while the
// offer still gathers withdraws it once it is made — no offer goes to the tab and the invite frees its
// place — and the access chosen meanwhile is the one the invite takes.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { FakeRTCPeerConnection } from '../../helpers/fakeRtc.js';
import { PairController } from '../../../js/net/pair/controller.js';
import { ConnectionManager } from '../../../js/net/connectionManager.js';
import { TabRelay } from '../../../js/net/pair/rtc/tabs.js';
import { until } from '../../helpers/timers.js';
import { STORE } from '../../helpers/pairRig.js';

const hostRig = () => {
  const host = new PairController({ connections: new ConnectionManager(), activeProjectId: null, storage: { store: STORE } },
    { RTCPeerConnectionImpl: FakeRTCPeerConnection, name: () => 'Host' });
  const sent = [];
  host.relay.invite = (to, offer) => { sent.push([to, offer]); return new Promise(() => {}); };
  return { host, sent };
};
// A real channel whose every delivery to its relay is recorded in `heard` once the relay has read it.
const heardBy = (heard) => class extends BroadcastChannel {
  set onmessage(fn) { super.onmessage = (e) => { fn(e); heard.push(e.data); }; }
  get onmessage() { return super.onmessage; }
};
const settle = async () => { for (let i = 0; i < 20; i++) await new Promise((r) => setTimeout(r, 0)); };

test('Cancel while the offer gathers: the invite is withdrawn once made and nothing is sent', async (t) => {
  const { host, sent } = hostRig();
  t.after(() => host.dispose());
  const inviting = host.inviteTab('t1', 'view');
  host.cancelTabInvite('t1');
  await assert.rejects(inviting, { code: 'cancelled' });
  await settle();
  assert.deepEqual(sent, [], 'no offer reached the tab');
  assert.equal(host.inviteRoom, PAIR.caps.maxGuests, 'the invite made after the cancel is closed');
});

test('the access chosen while it gathers is the one its offer carries', async (t) => {
  const { host, sent } = hostRig();
  t.after(() => host.dispose());
  let made = null;
  const invite = host.invite.bind(host);
  host.invite = async () => (made = await invite());
  host.inviteTab('t2', 'view').catch(() => {});
  host.setTabInviteAccess('t2', 'edit');
  await settle();
  assert.equal(sent.length, 1);
  assert.equal(made.access, 'edit');
  host.cancelTabInvite('t2');
});

test('a second invite to one tab replaces the first, whose clock then takes nothing of the second', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const a = new TabRelay({ name: () => 'A' });
  const b = new TabRelay({ name: () => 'B' });
  const offers = [];
  b.onOffer((o) => offers.push(o));
  const first = a.invite(b.id, { code: 'ONE' }, 20);
  const second = a.invite(b.id, { code: 'TWO' }, 2000);
  await assert.rejects(first, (e) => e.code === 'replaced');
  t.mock.timers.tick(40);
  await until(() => offers.at(-1)?.code === 'TWO', 'the second offer arrived');
  offers.at(-1).reply('ANSWER');
  assert.equal(await second, 'ANSWER');
  a.close(); b.close();
});

test('offers from tabs that never withdrew are held up to caps.maxGuests, the oldest dropped first', async () => {
  const b = new TabRelay({ name: () => 'B' });
  const offers = [];
  b.onOffer((o) => offers.push(o));
  const raw = new BroadcastChannel('stencil_pair');
  for (let i = 0; i < PAIR.caps.maxGuests + 3; i++) raw.postMessage({ t: 'offer', from: `gone${i}`, to: b.id, code: 'C' });
  await until(() => offers.length === PAIR.caps.maxGuests + 3, 'every offer arrived');
  assert.deepEqual(offers.map((o) => o.signal.aborted), offers.map((_, i) => i < 3));
  raw.close(); b.close();
});

test('a tab\'s name crosses the relay cut by code points, and one longer than caps.maxNameChars is dropped', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const long = '\u{1F600}'.repeat(PAIR.caps.maxNameChars + 3);
  const a = new TabRelay({ name: () => long });
  const heard = [];
  const b = new TabRelay({ name: () => 'B', BroadcastChannelImpl: heardBy(heard) });
  const discovering = b.discover(40);
  await until(() => heard.some((d) => d.t === 'here' && d.from === a.id), 'the roll call answered');
  t.mock.timers.tick(40);
  const seen = await discovering;
  assert.equal(seen.find((t) => t.id === a.id).name, '\u{1F600}'.repeat(PAIR.caps.maxNameChars), 'cut whole: no half surrogate');
  const raw = new BroadcastChannel('stencil_pair');
  const offers = [];
  a.onOffer((o) => offers.push(o));
  raw.postMessage({ t: 'offer', from: 'x', to: a.id, code: 'C', name: '\u{1F600}'.repeat(PAIR.caps.maxNameChars) });
  raw.postMessage({ t: 'offer', from: 'y', to: a.id, code: 'C', name: '\u{1F600}'.repeat(PAIR.caps.maxNameChars + 1) });
  await until(() => offers.length === 2, 'both offers arrived');
  assert.deepEqual(offers.map((o) => o.name.length), [PAIR.caps.maxNameChars * 2, 0]);
  raw.close(); a.close(); b.close();
});

test('an answer past the code cap rejects the invite at once, not at its timeout', async (t) => {
  const a = new TabRelay({ name: () => 'A' });
  const b = new TabRelay({ name: () => 'B' });
  const raw = new BroadcastChannel('stencil_pair');
  t.after(() => { a.close(); b.close(); raw.close(); });
  b.onOffer(() => raw.postMessage({ t: 'answer', to: a.id, from: b.id, code: 'x'.repeat(PAIR.code.maxCodeChars + 1) }));
  // The timeout's own rejection carries no code, so `badCode` alone says the answer settled it, not the clock.
  await assert.rejects(a.invite(b.id, { code: 'ONE' }, 60_000), (e) => e.code === 'badCode');
});
