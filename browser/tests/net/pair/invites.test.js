// A host's code invites (contract §8, Invites), over a fake RTCPeerConnection: each guest keeps its
// own verification code, a bad paste leaves the invite open, a failed connection spends it and
// frees its place, and an invite left unanswered expires.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { FakeRTCPeerConnection } from '../../helpers/fakeRtc.js';
import { answerInvite } from '../../../js/net/pair/rtc/invite.js';
import { PairController } from '../../../js/net/pair/controller.js';
import { ConnectionManager } from '../../../js/net/connectionManager.js';

const RTC = { RTCPeerConnectionImpl: FakeRTCPeerConnection };
const STORE = { get: () => null, getMeta: () => null, upsert: () => {}, list: () => [] };   // nothing shared
const controller = (name) => new PairController({ connections: new ConnectionManager(), activeProjectId: null, storage: { store: STORE } },
  { ...RTC, name: () => name });
const until = async (ok, ms = 2000) => {
  for (const end = Date.now() + ms; !ok() && Date.now() < end;) await new Promise((r) => setTimeout(r, 5));
  assert.ok(ok(), 'timed out');
};

test('two guests each keep their own verification code, beside their own name', async (t) => {
  const host = controller('Host');
  const guests = [controller('Ann'), controller('Bob')];
  t.after(() => { for (const c of [host, ...guests]) c.dispose(); });
  const codes = [];
  for (const g of guests) {
    const inv = await host.invite();
    const joined = await g.join(inv.code);
    codes.push((await inv.accept(joined.code)).verification);
    await joined.joined;
  }
  await until(() => host.state.peers.length === 2);
  const byName = Object.fromEntries(host.state.peers.map((p) => [p.name, p.verification]));
  assert.deepEqual(byName, { Ann: codes[0], Bob: codes[1] });
  assert.deepEqual(guests.map((g) => g.verification), codes, 'each guest sees the code the host lists for it');
  assert.notEqual(codes[0], codes[1], 'two links, two codes');
});

test('a bad paste leaves the invite open; a decoded answer whose connection fails spends it', async (t) => {
  const host = controller('Host');
  t.after(() => host.dispose());
  const inv = await host.invite();
  const room = host.inviteRoom;
  await assert.rejects(inv.accept('not a code'));
  assert.equal(inv.spent, false, 'the paste can be corrected');
  assert.equal(host.inviteRoom, room, 'and the invite still holds its place');
  const gone = await answerInvite(inv.code, { name: 'Ann', ...RTC });
  gone.cancel();   // the guest's side is gone before the host applies its answer
  await assert.rejects(inv.accept(gone.code));
  assert.equal(inv.spent, true, 'a decoded answer used the invite up');
  assert.equal(host.inviteRoom, room + 1, 'its place is free for a new invite');
});

test('an invite left unanswered expires after inviteTtl and frees its place', async (t) => {
  const host = controller('Host');
  t.after(() => host.dispose());
  assert.equal(host.inviteTtl, PAIR.timing.inviteTtlMs);
  host.inviteTtl = 20;
  const inv = await host.invite();
  const room = host.inviteRoom;
  await until(() => inv.expired);
  assert.equal(host.inviteRoom, room + 1);
  await assert.rejects(inv.accept('anything'), 'an expired invite takes no answer');
});

test('a cancelled answer gives up at once: its link settles and its open timer goes', async () => {
  const host = controller('Host');
  try {
    const inv = await host.invite();
    const answer = await answerInvite(inv.code, { name: 'Ann', ...RTC });
    answer.cancel();
    const settled = await Promise.race([answer.link.then(() => 'opened', () => 'rejected'),
      new Promise((r) => setTimeout(() => r('still waiting'), 200))]);
    assert.equal(settled, 'rejected', 'not left waiting out timing.helloTimeoutMs');
  } finally { host.dispose(); }
});


test('two invites at once host one pairing, and a dispose leaves no connection behind', async () => {
  const connections = new ConnectionManager();
  const host = new PairController({ connections, activeProjectId: null, storage: { store: STORE } }, { ...RTC, name: () => 'Host' });
  const both = await Promise.allSettled([host.invite(), host.invite()]);
  assert.equal(connections.urls.length, 1, 'one own guest, not two');
  assert.ok(both.some((r) => r.status === 'fulfilled'));
  host.dispose();
  assert.deepEqual(connections.urls, [], 'the pairing took its connection with it');
});
