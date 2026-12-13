// The shared chat on the wire (contracts/pair §6c) between two PairSessions over a loopback link: a guest
// hears nothing until the host shares, then its transcript from the start and every entry after; a guest
// joining later is sent all of it; a viewer may post; a message while not shared is 409; stopping says so.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { RECORD } from '../../helpers/coEditRig.js';
import { ConnectionManager } from '../../../js/net/connectionManager.js';
import { loopbackPair } from '../../../js/net/pair/link.js';
import { PairSession } from '../../../js/net/pair/session.js';
import { chatEventOf } from '../../../js/net/pair/chat.js';
import { SECRET } from '../../helpers/pairRig.js';
import { until } from '../../helpers/timers.js';

const ENTRY = { record: { ...RECORD, id: 'p1', name: 'Shared', createdAt: 1, updatedAt: 2, version: 0 }, layout: { lines: [] } };

const hostWith = async () => {
  const host = new PairSession({ connections: new ConnectionManager({}), name: 'Host' });
  const address = await host.host({ entries: [ENTRY] });
  return { host, address };
};
const join = async (host, address, { access = 'edit', name = 'Ann' } = {}) => {
  const conns = new ConnectionManager({});
  const [a, b] = loopbackPair();
  host.addGuestLink(a, { secret: SECRET, access });
  const guest = new PairSession({ connections: conns, name });
  const heard = [];
  guest.onChat((c) => heard.push(c));
  await guest.join(b, { secret: SECRET });
  return { guest, heard, conn: conns.get(address) };
};

test('nothing until the host shares; then the transcript from the start, each entry after, and the stop', async () => {
  const { host, address } = await hostWith();
  const { guest, heard } = await join(host, address);
  host.chat.entry({ id: 1, role: 'user', text: 'not yet' });
  host.chat.share([{ id: 1, role: 'user', text: 'hello', by: 'Host' }, { id: 2, role: 'assistant', text: '…', pending: true }]);
  await until(() => heard.length >= 4);
  // One ordered link: an entry sent before the share would have been heard before it.
  assert.deepEqual(heard[0], { on: true }, 'an entry while not shared is dropped');
  assert.equal(heard.length, 4);
  assert.deepEqual(heard[1].entry, { id: 1, role: 'user', text: 'hello', by: 'Host', pending: false, images: [] });
  assert.equal(heard[2].entry.pending, true);
  assert.deepEqual(heard[3], { ready: false }, 'then whether the host\'s assistant answers');
  host.chat.entry({ id: 2, role: 'assistant', text: 'Done.' });
  await until(() => heard.length === 5);
  assert.deepEqual(heard[4].entry, { id: 2, role: 'assistant', text: 'Done.', by: '', pending: false, images: [] }, 'an assistant entry names no sender');
  host.chat.status(true);
  await until(() => heard.length === 6);
  assert.deepEqual(heard[5], { ready: true }, 'a change of the host\'s assistant is sent as it happens');
  host.chat.share(null);
  await until(() => heard.length === 7);
  assert.deepEqual(heard[6], { on: false });
  host.chat.status(false);
  host.chat.share([]);
  await until(() => heard.length >= 8);
  assert.deepEqual(heard[7], { on: true }, 'nothing of the status while the host did not share: the next word is the new share');
  guest.leave(); host.leave();
});

test('a guest joining while the host shares is sent all of it, capped at maxChatEntries', async () => {
  const { host, address } = await hostWith();
  const many = Array.from({ length: PAIR.caps.maxChatEntries + 5 }, (_, i) => ({ id: i + 1, role: 'user', text: `m${i + 1}`, by: 'Host' }));
  host.chat.share(many);
  const { guest, heard } = await join(host, address);
  await until(() => heard.length === PAIR.caps.maxChatEntries + 2);
  assert.deepEqual(heard[0], { on: true });
  assert.equal(heard[1].entry.text, 'm6', 'the oldest past the cap stay on the host');
  assert.equal(heard.at(-2).entry.text, `m${many.length}`);
  assert.deepEqual(heard.at(-1), { ready: false });
  guest.leave(); host.leave();
});

test('a replaced entry keeps its place: a guest joining later hears the transcript in the order its entries began', async () => {
  const { host, address } = await hostWith();
  host.chat.share([{ id: 1, role: 'user', text: 'draw it', by: 'Host' }, { id: 2, role: 'assistant', text: '…', pending: true }]);
  host.chat.entry({ id: 3, role: 'user', text: 'and tint it', by: 'Host' });
  host.chat.entry({ id: 2, role: 'assistant', text: 'Drawn.' });
  const { guest, heard } = await join(host, address);
  await until(() => heard.length === 5);
  assert.deepEqual(heard.slice(1, 4).map((c) => [c.entry.id, c.entry.text]), [[1, 'draw it'], [2, 'Drawn.'], [3, 'and tint it']]);
  guest.leave(); host.leave();
});

test('a guest\'s message reaches the host by its name — a viewer\'s too; not shared is 409, empty or long is 400', async () => {
  const { host, address } = await hostWith();
  const posts = [];
  host.onChatPost((p) => posts.push(p));
  const ann = await join(host, address, { access: 'view', name: 'Ann' });
  await assert.rejects(ann.guest.postChat('hi'), (e) => e.status === 409);
  host.chat.share([]);
  await ann.guest.postChat('  what is this?  ');
  await until(() => posts.length === 1);
  assert.equal(posts[0].text, 'what is this?');
  assert.equal(posts[0].guest.name, 'Ann');
  assert.equal(posts[0].guest.access, 'view', 'the host learns the sender is a viewer');
  await assert.rejects(ann.guest.postChat('   '), (e) => e.status === 400);
  await assert.rejects(ann.guest.postChat('x'.repeat(PAIR.caps.maxChatChars + 1)), (e) => e.status === 400);
  assert.equal(posts.length, 1);
  ann.guest.leave(); host.leave();
});

test('a guest drops a malformed chat event', () => {
  assert.deepEqual(chatEventOf({ type: 'chat', on: true }), { on: true });
  assert.equal(chatEventOf({ type: 'chat', on: 'yes' }), null);
  assert.deepEqual(chatEventOf({ type: 'chatStatus', ready: true }), { ready: true });
  assert.equal(chatEventOf({ type: 'chatStatus', ready: 1 }), null);
  const ok = { type: 'chatEntry', id: 3, role: 'assistant', text: 'x', by: '', pending: false };
  assert.ok(chatEventOf(ok));
  for (const bad of [{ id: 0 }, { id: 1.5 }, { id: 2 ** 31 + 1 }, { role: 'system' }, { text: 7 }, { by: null }, { pending: 'no' }])
    assert.equal(chatEventOf({ ...ok, ...bad }), null, JSON.stringify(bad));
  assert.equal(chatEventOf({ ...ok, by: 'A\u0007nn' }).entry.by, 'Ann', 'control characters leave the name');
  assert.equal(chatEventOf({ ...ok, text: 'y'.repeat(PAIR.caps.maxChatChars + 9) }).entry.text.length, PAIR.caps.maxChatChars);
});

test('a message from an earlier sharing answered late frees no place in the next one (caps.maxChatPendingPerGuest)', async () => {
  const { host, address } = await hostWith();
  const { guest } = await join(host, address);
  const posts = [];
  host.onChatPost((p) => posts.push(p));
  host.chat.share([]);
  await guest.postChat('first');
  host.chat.share(null);
  host.chat.share([]);
  for (let i = 0; i < PAIR.caps.maxChatPendingPerGuest; i++) await guest.postChat(`m${i}`);
  posts[0].done();   // the first sharing's message, answered only now
  await assert.rejects(guest.postChat('one too many'), (e) => e.status === 429);
  guest.leave(); host.leave();
});
