// The WebRTC body over a fake RTCPeerConnection: an invite code answered by a guest opens one link
// both sides verify with the same code, a pairing runs over it, and the tab relay carries the
// codes between two tabs of one browser.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { FakeRTCPeerConnection, live } from '../../helpers/fakeRtc.js';
import { createInvite, answerInvite } from '../../../js/net/pair/rtc/invite.js';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { TabRelay, tabLabel } from '../../../js/net/pair/rtc/tabs.js';
import { PairSession } from '../../../js/net/pair/session.js';
import { ConnectionManager } from '../../../js/net/connectionManager.js';
import { seededStore } from '../../helpers/pairRig.js';
import { until } from '../../helpers/timers.js';

const RTC = { RTCPeerConnectionImpl: FakeRTCPeerConnection };

test('an invite answered opens one link, and both sides show the same verification code', async () => {
  const invite = await createInvite({ name: 'Host', ...RTC });
  assert.ok(invite.code.startsWith(PAIR.code.offerPrefix));
  const answer = await answerInvite(invite.code, { name: 'Ann', ...RTC });
  assert.ok(answer.code.startsWith(PAIR.code.answerPrefix));
  assert.equal(answer.hostName, 'Host');
  assert.equal(answer.secret, invite.secret);
  const host = await invite.accept(answer.code);
  const guestLink = await answer.link;
  assert.equal(host.peerName, 'Ann');
  assert.match(host.verification, /^\d{8}$/);
  assert.equal(host.verification, answer.verification);
  const got = new Promise((r) => guestLink.onMessage(r));
  host.link.send(new Uint8Array([8, 1, 0, 0, 0, 0, 0, 0, 0, 0]));
  assert.deepEqual([...(await got)], [8, 1, 0, 0, 0, 0, 0, 0, 0, 0]);
  await assert.rejects(invite.accept(answer.code), /already answered/);
  host.link.close();
  await until(() => guestLink.closed && live.size === 0, 'the guest\'s link and both peer connections closed');
});

test('a pairing runs over the WebRTC link: the guest lists the host\'s projects', async () => {
  const host = new PairSession({ connections: new ConnectionManager(), name: 'Host' });
  const store = seededStore();
  await host.host({ entries: store.ids.map((id) => ({ record: store.get(id).project, layout: store.get(id).layout })) });
  const invite = await createInvite({ name: 'Host', ...RTC });
  const answer = await answerInvite(invite.code, { name: 'Ann', ...RTC });
  const accepted = invite.accept(answer.code).then(({ link }) => host.addGuestLink(link, { access: 'edit', secret: invite.secret }));
  const guestConns = new ConnectionManager();
  const guest = new PairSession({ connections: guestConns, name: 'Ann' });
  await guest.join(await answer.link, { secret: answer.secret });
  await accepted;
  const list = await guestConns.get(guest.address).listProjects();
  assert.deepEqual(list.map((p) => p.id), ['p1', 'p2']);
  guest.leave(); host.leave();
  await until(() => live.size === 0, 'both peer connections closed');
});

test('the tab relay: a roll call finds the other tab, which answers an invite or declines one', async () => {
  const a = new TabRelay({ name: () => 'Tab A' });
  const b = new TabRelay({ name: () => 'Tab B' });
  let decline = false;
  b.onOffer((o) => { assert.equal(o.name, 'Host A'); if (decline) o.decline(); else o.reply(`answer-for:${o.code}`); });
  const tabs = await a.discover(50);
  assert.deepEqual(tabs, [{ id: b.id, name: 'Tab B' }]);
  assert.equal(await a.invite(b.id, { code: 'OFFER', name: 'Host A' }), 'answer-for:OFFER');
  decline = true;
  await assert.rejects(a.invite(b.id, { code: 'OFFER', name: 'Host A' }), (e) => e.code === 'refused');
  a.close(); b.close();
});

test('a relay message that is not addressed here, or not well formed, is ignored', async () => {
  const a = new TabRelay({ name: () => 'A' });
  const b = new TabRelay({ name: () => 'B' });
  const c = new TabRelay({ name: () => 'C' });
  const seen = [];
  b.onOffer((o) => seen.push(['b', o.code]));
  c.onOffer((o) => seen.push(['c', o.code]));
  const raw = new BroadcastChannel('stencil_pair');
  raw.postMessage({ t: 'offer', from: 'x', to: b.id, code: 42 });
  raw.postMessage('junk');
  const p = a.invite(b.id, { code: 'ONE' }, 2000);
  // One sender's messages arrive in order: C hears its own invite after it heard, and ignored, B's.
  const q = a.invite(c.id, { code: 'TWO' }, 2000);
  await until(() => seen.length >= 2, 'both invites arrived');
  assert.deepEqual(seen, [['b', 'ONE'], ['c', 'TWO']]);
  raw.close(); a.close(); b.close(); c.close();
  await assert.rejects(p, /relay closed/);
  await assert.rejects(q, /relay closed/);
});

test('a withdrawn tab invite rejects as cancelled, and the other tab\'s offer signal aborts', async () => {
  const a = new TabRelay({ name: () => 'A' });
  const b = new TabRelay({ name: () => 'B' });
  const offers = [];
  b.onOffer((o) => offers.push(o));
  const p = a.invite(b.id, { code: 'ONE' }, 2000);
  await until(() => offers.length === 1, 'the offer arrived');
  assert.equal(offers[0].signal.aborted, false);
  a.withdraw(b.id);
  await assert.rejects(p, (e) => e.code === 'cancelled');
  await until(() => offers[0].signal.aborted, 'the other tab heard the withdrawal');
  a.withdraw(b.id);   // nothing left to take back
  a.close(); b.close();
});

test('a tab is named by its picture, not the device every sibling tab shares', () => {
  assert.equal(tabLabel('beach'), 'Tab · beach');
  assert.equal(tabLabel(''), 'Tab with no image');
  assert.equal(tabLabel(undefined), 'Tab with no image');
});
