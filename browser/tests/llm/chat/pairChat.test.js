// The shared chat over the app's transcript (js/llm/chat/pairChat.js, contracts/pair §6c): the host's rows
// out and a clear restarting the guests', guests' messages answered in turn (a viewer's with nothing changed),
// a guest's own transcript set aside, held from saving and put back, its sends going to the host; and a
// viewer's own assistant changing nothing.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { appendChatRow, chatLog, clearChatLog, runLoggedChatTurn, sharedChatController,
  updateChatRow } from '../../../js/llm/chat/session.js';
import { wirePairChat, viewerOwnNote } from '../../../js/llm/chat/pairChat.js';
import { guestOpsNote, viewerGuestNote } from '../../../js/llm/chat/pairTurns.js';
import { fakePairCtl, pairChatApp, until } from '../../helpers/pairChatRig.js';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { assistantLock, reportOwnProbe, sharedAssistant, sharedProbe } from '../../../js/llm/chat/hostAssistant.js';
import { gearStatusRows } from '../../../js/ui/chat/geometry.js';
import { loadLlmSettings } from '../../../js/llm/settings.js';
import { createAssistantApi } from '../../../js/console/api/assistantApi.js';

const fakeCtl = fakePairCtl;
const fresh = (send) => pairChatApp({ send: send || (async (text) => ({ reply: `re: ${text}`, warnings: [], results: [] })) });
const OK = async () => ({ ok: true });

test('as host, sharing sends the transcript, then each change; a clear restarts every guest\'s', async (t) => {
  const { app } = fresh();
  const ctl = fakeCtl({ role: 'host', status: 'hosting' });
  const off = wirePairChat(app, ctl, { probe: OK });
  t.after(off);
  appendChatRow({ role: 'user', text: 'before' });
  assert.deepEqual(ctl.shared, [], 'nothing leaves before the host shares');
  ctl.set({ chatShare: true });
  assert.deepEqual(ctl.shared.at(-1).map((e) => [e.role, e.text, e.by]), [['user', 'before', 'Studio']]);
  const row = appendChatRow({ role: 'assistant', text: '…', pending: true });
  assert.deepEqual(ctl.entries.at(-1), { id: row.id, role: 'assistant', text: '…', by: '', pending: true, images: [] });
  updateChatRow(row.id, { pending: false, text: 'Sure.' });
  assert.equal(ctl.entries.at(-1).text, 'Sure.');
  const sends = ctl.entries.length;
  updateChatRow(row.id, {});
  assert.equal(ctl.entries.length, sends, 'an unchanged row is not sent again');
  clearChatLog();
  assert.deepEqual(ctl.shared.at(-1), [], 'a clear restarts every guest\'s transcript empty');
  ctl.set({ chatShare: false });
  assert.equal(ctl.shared.at(-1), null, 'stopping says so');
});

test('as host, guests\' messages are answered in turn, by name; a viewer\'s refuses every edit', async (t) => {
  const { app, asked } = fresh();
  const ctl = fakeCtl({ role: 'host', status: 'hosting', chatShare: true,
    peers: [{ id: 'g2', name: 'Ann', access: 'edit' }, { id: 'g3', name: 'Bob', access: 'view' }] });
  const off = wirePairChat(app, ctl, { probe: OK });
  t.after(off);
  ctl.set({});
  let freed = 0;
  const done = () => { freed += 1; };
  ctl.emit('chatPost', { guest: { id: 'g2', name: 'Ann', access: 'edit' }, text: 'draw a line', done });
  ctl.emit('chatPost', { guest: { id: 'g3', name: 'Bob', access: 'view' }, text: 'crop it', done });
  assert.ok(await until(() => asked.length === 2 && freed === 2), 'both answered');
  assert.deepEqual(asked.map((a) => a.text), ['draw a line', 'crop it'], 'one at a time, in order');
  assert.deepEqual(asked.map((a) => a.refuseEdits.peer), [true, true]);
  assert.deepEqual(asked[0].refuseEdits.judge(), { ops: PAIR.chat.guestOps, note: guestOpsNote('Ann') }, 'an editor\'s request edits the picture, no more');
  assert.deepEqual(asked[1].refuseEdits.judge(), { ops: [], note: viewerGuestNote('Bob') });
  const users = chatLog().filter((r) => r.role === 'user');
  assert.deepEqual(users.map((r) => r.by), ['Ann', 'Bob'], 'each message is its sender\'s');
});

test('as guest, the host\'s transcript replaces its own, held from saving; sends go to the host; its own comes back', async (t) => {
  const { app, asked } = fresh();
  const held = [];
  app.chatPersistence = { hold: (on) => { held.push(on); return false; }, projectOpened: () => assert.fail('the same project needs no reload') };
  const ctl = fakeCtl({ role: 'guest', status: 'joined' });
  const off = wirePairChat(app, ctl, { probe: OK });
  t.after(off);
  appendChatRow({ role: 'user', text: 'mine' });
  ctl.emit('chat', { on: true });
  assert.deepEqual(chatLog(), [], 'its own rows leave');
  assert.deepEqual(held, [true]);
  ctl.emit('chat', { entry: { id: 7, role: 'user', text: 'hello', by: 'Studio', pending: false } });
  ctl.emit('chat', { entry: { id: 8, role: 'assistant', text: '…', by: '', pending: true } });
  ctl.emit('chat', { entry: { id: 8, role: 'assistant', text: 'Hi!', by: '', pending: false } });
  assert.deepEqual(chatLog().map((r) => [r.role, r.text, r.by ?? '']), [['user', 'hello', 'Studio'], ['assistant', 'Hi!', '']]);
  const hooks = [];
  const res = await runLoggedChatTurn(sharedChatController(app), 'my question',
    { onResult: (r) => hooks.push(`result ${r.kind}`), cleanup: () => hooks.push('cleanup') });
  assert.deepEqual(ctl.posted.map((p) => p.text), ['my question'], 'the host gets it');
  assert.equal(res.kind, 'shared');
  assert.deepEqual(hooks, ['result shared', 'cleanup'], 'the surface is told and freed: a send left "sending" refused the next');
  assert.equal(asked.length, 0, 'its own assistant is not asked');
  assert.equal(chatLog().length, 2, 'nothing is added here: the host sends the entry back');
  ctl.emit('chat', { on: false });
  assert.deepEqual(chatLog().map((r) => r.text), ['mine'], 'its own transcript is back');
  assert.deepEqual(held, [true, false]);
  await runLoggedChatTurn(sharedChatController(app), 'local again', {});
  assert.equal(asked.length, 1, 'its own assistant answers again');
});

test('as guest, the pairing ending puts its own transcript back', (t) => {
  const { app } = fresh();
  const ctl = fakeCtl({ role: 'guest', status: 'joined' });
  const off = wirePairChat(app, ctl, { probe: OK });
  t.after(off);
  appendChatRow({ role: 'assistant', text: 'kept' });
  ctl.emit('chat', { on: true });
  ctl.emit('chat', { entry: { id: 1, role: 'user', text: 'host', by: 'Studio', pending: false } });
  assert.notEqual(assistantLock(), '');
  ctl.set({ status: 'ended' });
  assert.deepEqual(chatLog().map((r) => r.text), ['kept']);
  assert.equal(assistantLock(), '', 'its own settings are free again');
});

test('a viewer guest\'s own assistant turn changes nothing and says why', async (t) => {
  const { app, asked } = fresh();
  const ctl = fakeCtl({ role: 'guest', status: 'joined', peerName: 'Studio' });
  const off = wirePairChat(app, ctl, { probe: OK });
  t.after(off);
  ctl.viewingNow = true;
  await runLoggedChatTurn(sharedChatController(app), 'make it red', {});
  assert.equal(asked[0].refuseEdits, viewerOwnNote('Studio'));
  ctl.viewingNow = false;
  await runLoggedChatTurn(sharedChatController(app), 'make it red', {});
  assert.equal(asked[1].refuseEdits, '', 'an editor\'s may edit');
});

test('as host, whether its assistant answers reaches the guests while it shares, and only then', async (t) => {
  const { app } = fresh();
  const ctl = fakeCtl({ role: 'host', status: 'hosting' });
  const off = wirePairChat(app, ctl, { probe: OK });
  t.after(off);
  reportOwnProbe({ ok: true });
  assert.deepEqual(ctl.statuses, [], 'nothing before it shares');
  ctl.set({ chatShare: true });
  assert.ok(await until(() => ctl.statuses.length === 2), 'the check as sharing starts answered');
  const setUp = loadLlmSettings().provider !== 'none';
  assert.deepEqual(ctl.statuses, [setUp, true], 'whether one is set up, before the transcript; then a check');
  reportOwnProbe({ ok: false });
  assert.deepEqual(ctl.statuses, [setUp, true, false], 'and each of its own probes after');
  ctl.set({ chatShare: false });
  reportOwnProbe({ ok: true });
  assert.deepEqual(ctl.statuses, [setUp, true, false]);
});

test('as guest, the host\'s assistant stands in for its own: its status, and its own settings locked until it ends', (t) => {
  const { app } = fresh();
  const ctl = fakeCtl({ role: 'guest', status: 'joined', peerName: 'Studio' });
  const off = wirePairChat(app, ctl, { probe: OK });
  t.after(off);
  const { api } = createAssistantApi({ app, guard: (x) => x });
  assert.equal(assistantLock(), '');
  ctl.emit('chat', { on: true });
  assert.deepEqual(sharedAssistant(), { host: 'Studio', ok: null }, 'unknown until the host says');
  assert.match(assistantLock(), /^Studio shares its assistant chat/);
  assert.throws(() => api.llm.setup({ model: 'mine' }), /Studio shares its assistant chat/, 'scripting cannot change it');
  assert.throws(() => api.llm.forgetKey(), /shares its assistant chat/);
  ctl.emit('chat', { ready: true });
  const rows = gearStatusRows(sharedProbe());
  assert.deepEqual(rows.map((r) => r.value), ["Studio's — shared over the pairing", 'Connected']);
  assert.equal(rows[1].state, 'ok');
  ctl.emit('chat', { ready: false });
  assert.equal(gearStatusRows(sharedProbe())[1].state, 'error');
  ctl.emit('chat', { on: false });
  assert.equal(sharedAssistant(), null);
  assert.equal(assistantLock(), '', 'its own settings are its own again');
  ctl.emit('chat', { on: true });
  ctl.set({ status: 'ended' });
  assert.equal(assistantLock(), '', 'and when the pairing ends');
});

test('as guest, a restarted transcript keeps its own set aside and what it knows of the host\'s assistant', (t) => {
  const { app } = fresh();
  const ctl = fakeCtl({ role: 'guest', status: 'joined', peerName: 'Studio' });
  const off = wirePairChat(app, ctl, { probe: OK });
  t.after(off);
  ctl.emit('chat', { ready: true });
  assert.equal(sharedAssistant(), null, 'a status before the host shares is dropped');
  appendChatRow({ role: 'user', text: 'mine' });
  ctl.emit('chat', { on: true });
  ctl.emit('chat', { ready: true });
  ctl.emit('chat', { entry: { id: 1, role: 'user', text: 'one', by: 'Studio', pending: false } });
  ctl.emit('chat', { on: true });   // the host cleared: its transcript restarts
  assert.deepEqual(chatLog(), []);
  assert.equal(sharedAssistant().ok, true, 'no false "waiting" between the restart and its status');
  ctl.emit('chat', { on: false });
  assert.deepEqual(chatLog().map((r) => r.text), ['mine'], 'its own, set aside once, comes back');
});

test('as host, sharing stopped with guests\' messages waiting answers no more of them', async (t) => {
  let release;
  const gate = new Promise((r) => { release = r; });
  const { app, asked } = fresh(async () => { await gate; return { reply: 'ok', warnings: [], results: [] }; });
  const ctl = fakeCtl({ role: 'host', status: 'hosting', chatShare: true, peers: [{ id: 'g2', name: 'Ann', access: 'edit' }] });
  const off = wirePairChat(app, ctl, { probe: OK });
  t.after(off);
  ctl.set({});
  let freed = 0;
  const post = (text) => ctl.emit('chatPost', { guest: { id: 'g2', name: 'Ann', access: 'edit' }, text, done: () => { freed += 1; } });
  post('first');
  post('second');
  assert.ok(await until(() => asked.length === 1), 'the first is being answered');
  ctl.set({ chatShare: false });
  assert.equal(freed, 1, 'the waiting one gives its place back at once');
  release();
  assert.ok(await until(() => freed === 2), 'the one running finishes');
  assert.deepEqual(asked.map((a) => a.text), ['first'], 'the waiting one is not asked');
  // Messages are answered in the order they came: one still waiting would be asked before the next.
  ctl.set({ chatShare: true });
  post('third');
  assert.ok(await until(() => freed === 3));
  assert.deepEqual(asked.map((a) => a.text), ['first', 'third'], 'and a later sharing never answers what waited before');
});
