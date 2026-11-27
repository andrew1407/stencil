// Following the host's editor (net/pair/follow.js, contract §6a): the setting, the focus event's
// validation, and the guest's one question per pairing.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFollow, writeFollow, PairFollow } from '../../../js/net/pair/follow.js';
import { focusOf } from '../../../js/net/pair/follow.js';

const memory = () => { const m = new Map(); return { getItem: (k) => m.get(k) ?? null, setItem: (k, v) => m.set(k, String(v)) }; };

test('following is on until the host turns it off, and a storage that throws reads as on', () => {
  const s = memory();
  assert.equal(readFollow(s), true);
  writeFollow(false, s);
  assert.equal(readFollow(s), false);
  writeFollow(true, s);
  assert.equal(readFollow(s), true);
  assert.equal(readFollow({ getItem() { throw new Error('denied'); } }), true);
});

test('a focus event is data: an id within its cap or null, a name stripped and capped', () => {
  assert.deepEqual(focusOf({ projectId: 'p1', name: 'Map\u0007' }), { projectId: 'p1', name: 'Map' });
  assert.deepEqual(focusOf({ projectId: null, name: 'ignored' }), { projectId: null, name: '' });
  assert.equal(focusOf({ projectId: 7 }), null);
  assert.equal(focusOf({ projectId: '' }), null);
  assert.equal(focusOf({ projectId: 'x'.repeat(129) }), null);
  assert.equal(focusOf({ projectId: 'p', name: 'n'.repeat(500) }).name.length, 200);
});

const guestRig = ({ work = true, answer = false } = {}) => {
  const calls = { asked: 0, opened: [], cleared: 0 };
  let linked = null;
  const session = { role: 'guest', status: 'joined', address: 'https://abc.pair.invalid', peerName: 'Ann' };
  const follow = new PairFollow({
    session: () => session, activeId: () => null, hasWork: () => work,
    linkedTo: () => linked, share: async () => {}, projectName: () => '',
    confirm: async () => { calls.asked += 1; return answer; },
    open: async (m) => { calls.opened.push(m.id); linked = m.id; },
    clear: () => { calls.cleared += 1; linked = null; }, notify: () => {},
  });
  return { follow, calls, session };
};

test('a guest with work of its own is asked once; declining keeps it, and the next lead is followed', async () => {
  const { follow, calls } = guestRig({ work: true, answer: false });
  await follow.follow({ projectId: 'p1', name: 'One' });
  assert.equal(calls.asked, 1);
  assert.deepEqual(calls.opened, []);
  await follow.follow({ projectId: 'p2', name: 'Two' });
  assert.equal(calls.asked, 1, 'asked at most once per pairing');
  assert.deepEqual(calls.opened, ['p2']);
  await follow.follow({ projectId: null, name: '' });
  assert.equal(calls.cleared, 1, 'the host cleared: so does the guest showing its project');
});

test('a guest with nothing open follows at once; a lead during the join waits for it', async () => {
  const { follow, calls, session } = guestRig({ work: false });
  session.status = 'joining';
  await follow.follow({ projectId: 'p1', name: 'One' });
  assert.deepEqual(calls.opened, []);
  session.status = 'joined';
  follow.joined();
  await new Promise((r) => setTimeout(r, 0));
  assert.deepEqual(calls.opened, ['p1']);
  assert.equal(calls.asked, 0);
});

test('an empty-editor lead leaves a guest on its own project alone', async () => {
  const { follow, calls } = guestRig({ work: true, answer: false });
  await follow.follow({ projectId: null, name: '' });
  assert.equal(calls.cleared, 0);
});

test('an empty editor on the host never spends the one question: the first real lead still asks', async () => {
  const { follow, calls } = guestRig({ work: true, answer: false });
  await follow.follow({ projectId: null, name: '' });
  assert.equal(calls.cleared, 0, 'nothing of the guest\'s own is cleared');
  await follow.follow({ projectId: 'p1', name: 'One' });
  assert.equal(calls.asked, 1);
  assert.deepEqual(calls.opened, [], 'kept on a no');
});

test('a lead that arrives under the open question opens nothing until it is answered', async () => {
  let answer;
  const rig = guestRig({ work: true });
  const asked = new Promise((r) => { answer = r; });
  const follow = new PairFollow({
    session: () => rig.session, activeId: () => null, hasWork: () => true, linkedTo: () => null, share: async () => {},
    projectName: () => '', confirm: () => asked, open: async (m) => { rig.calls.opened.push(m.id); }, clear: () => {}, notify: () => {},
  });
  const first = follow.follow({ projectId: 'p1', name: 'One' });
  await follow.follow({ projectId: 'p2', name: 'Two' });
  assert.deepEqual(rig.calls.opened, [], 'not under the prompt, whatever the answer will be');
  answer(true);
  await first;
  assert.deepEqual(rig.calls.opened, ['p2'], 'the yes opens where the host is now');
});

test('a no to the question also covers the lead that arrived under it', async () => {
  let answer;
  const rig = guestRig({ work: true });
  const follow = new PairFollow({
    session: () => rig.session, activeId: () => null, hasWork: () => true, linkedTo: () => null, share: async () => {},
    projectName: () => '', confirm: () => new Promise((r) => { answer = r; }), open: async (m) => { rig.calls.opened.push(m.id); },
    clear: () => {}, notify: () => {},
  });
  const first = follow.follow({ projectId: 'p1', name: 'One' });
  await follow.follow({ projectId: 'p2', name: 'Two' });
  answer(false);
  await first;
  assert.deepEqual(rig.calls.opened, []);
});

// Each open waits for its own release; `linked` follows the open that settles, as a load links the editor.
const slowRig = () => {
  const opened = [];
  const gates = [];
  let linked = null;
  const session = { role: 'guest', status: 'joined', address: 'https://abc.pair.invalid', peerName: 'Ann' };
  const follow = new PairFollow({
    session: () => session, activeId: () => null, hasWork: () => false,
    linkedTo: () => linked, share: async () => {}, projectName: () => '', confirm: async () => true,
    open: (m) => { opened.push(m.id); return new Promise((r) => gates.push(() => { linked = m.id; r(); })); },
    clear: () => { linked = null; }, notify: () => {},
  });
  return { follow, opened, gates, linked: () => linked };
};
const settle = () => new Promise((r) => setTimeout(r, 0));

test('focus P1 (slow) then P2 then P3: P2 is skipped, and the guest ends on the newest, P3', async () => {
  const { follow, opened, gates, linked } = slowRig();
  follow.follow({ projectId: 'p1', name: 'Big' });
  follow.follow({ projectId: 'p2', name: 'Small' });
  follow.follow({ projectId: 'p3', name: 'Newest' });
  assert.deepEqual(opened, ['p1'], 'nothing else opens while P1 loads');
  gates[0]();
  await settle();
  assert.deepEqual(opened, ['p1', 'p3']);
  gates[1]();
  await settle();
  assert.equal(linked(), 'p3');
});

test('a duplicate focus during an open opens once', async () => {
  const { follow, opened, gates } = slowRig();
  const first = follow.follow({ projectId: 'p1', name: 'One' });
  follow.follow({ projectId: 'p1', name: 'One' });
  gates[0]();
  await first;
  await settle();
  assert.deepEqual(opened, ['p1']);
});

test('the pairing ending during an open drops the focus that waited on it', async () => {
  const { follow, opened, gates } = slowRig();
  const first = follow.follow({ projectId: 'p1', name: 'One' });
  follow.follow({ projectId: 'p2', name: 'Two' });
  follow.reset();
  gates[0]();
  await first;
  await settle();
  assert.deepEqual(opened, ['p1']);
});

test('an open still loading when the pairing ends drops what it made once it lands', async () => {
  let land;
  const rig = guestRig({ work: false });
  const late = [];
  const follow = new PairFollow({
    session: () => rig.session, activeId: () => null, hasWork: () => false, linkedTo: () => null, share: async () => {},
    projectName: () => '', confirm: async () => true, open: () => new Promise((r) => { land = r; }), clear: () => {},
    notify: () => {}, late: (address) => late.push(address),
  });
  const opening = follow.follow({ projectId: 'p1', name: 'One' });
  await new Promise((r) => setTimeout(r, 0));
  follow.reset();   // the pairing ended under it
  land();
  await opening;
  assert.deepEqual(late, [rig.session.address]);
});

test('a late open that did land on the old pairing loses its stand-in; one that did not touches nothing', async () => {
  const { dropLateStandIn } = await import('../../../js/net/pair/guestEnd.js');
  const removed = [];
  const cleared = [];
  const app = { remoteLink: { address: 'https://abcd1234.pair.invalid', remoteId: 'p1' }, activeProjectId: 'L7',
    projectTransfer: { removeProject: (id) => removed.push(id) },
    storage: { newTemporary: () => cleared.push('editor') }, zoomPan: { syncViewportHeight: () => {} }, tabs: { reportActive: () => {} } };
  dropLateStandIn(app, 'https://abcd1234.pair.invalid');
  assert.deepEqual(removed, ['L7']);
  assert.deepEqual(cleared, ['editor'], 'the editor showing it clears first');
  assert.equal(app.remoteLink, null);
  const mine = { remoteLink: null, activeProjectId: 'L8', projectTransfer: { removeProject: (id) => removed.push(id) } };
  dropLateStandIn(mine, 'https://abcd1234.pair.invalid');
  assert.deepEqual(removed, ['L7'], 'the guest\'s own project is left alone');
});
