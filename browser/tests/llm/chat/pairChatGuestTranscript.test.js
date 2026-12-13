// A guest's side of the shared chat (js/llm/chat/pairChat.js, contracts/pair §6c): the host's transcript is
// held to caps.maxChatEntries, the oldest row leaving as its one card; its own transcript comes back when the
// project changed meanwhile unless saved chats swapped another in; and its Clear leaves the host's alone.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { appendChatRow, chatLog, clearSharedConversation, onChatLog, removeChatRow, resetChatLog,
  forgetChatController, sharedChatController } from '../../../js/llm/chat/session.js';
import { wirePairChat } from '../../../js/llm/chat/pairChat.js';
import { createChatPersistence } from '../../../js/llm/chat/persistence.js';
import { chatClearLock } from '../../../js/llm/chat/hostAssistant.js';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { stubDom, makeEl, rowsOf } from '../../helpers/chatTranscriptRig.js';
import { mockClock, runOut } from '../../helpers/timers.js';

const CAP = PAIR.caps.maxChatEntries;
const guest = () => {
  resetChatLog();
  const subs = { change: new Set(), chat: new Set(), chatPost: new Set() };
  const on = (k) => (cb) => { subs[k].add(cb); return () => subs[k].delete(cb); };
  const ctl = {
    state: { role: 'guest', status: 'joined', peerName: 'Studio', peers: [], shared: [] },
    viewing: () => false, displayName: () => 'Me', postChat: async () => {},
    onChange: on('change'), onChat: on('chat'), onChatPost: on('chatPost'),
    emit: (k, v) => { for (const cb of [...subs[k]]) cb(v); },
    set: (patch) => { Object.assign(ctl.state, patch); ctl.emit('change', ctl.state); },
  };
  const app = { storage: { activeId: 'p1' }, activeProjectId: 'p1' };
  forgetChatController(app);
  const cleared = [];
  sharedChatController(app, { create: () => ({ busy: false, clearConversation: () => cleared.push(1), seedHistory() {} }) });
  const off = wirePairChat(app, ctl, { probe: async () => ({ ok: true }) });
  const entry = (id, text = `e${id}`, more = {}) => ctl.emit('chat', { entry: { id, role: 'assistant', text, by: '', pending: false, ...more } });
  return { app, ctl, off, entry, cleared };
};

test('1000 host entries leave at most caps.maxChatEntries rows, the newest, and an update still lands on its row', (t) => {
  const { ctl, off, entry } = guest();
  t.after(off);
  ctl.emit('chat', { on: true });
  let most = 0;
  const stop = onChatLog((rows) => { most = Math.max(most, rows.length); });
  for (let id = 1; id <= 1000; id++) entry(id);
  stop();
  assert.equal(chatLog().length, CAP);
  assert.ok(most <= CAP + 1, `never more than the cap and the one arriving (${most})`);
  assert.deepEqual(chatLog().map((r) => r.text), Array.from({ length: CAP }, (_, i) => `e${1000 - CAP + 1 + i}`));
  const row = chatLog().find((r) => r.text === 'e900');
  entry(900, 'edited');
  assert.equal(chatLog().length, CAP, 'an update adds no row');
  assert.equal(chatLog().find((r) => r.id === row.id).text, 'edited');
  entry(1, 'late');
  assert.equal(chatLog().length, CAP, 'an id whose row left is a new entry, inside the cap');
  assert.equal(chatLog().at(-1).text, 'late');
});

test('removeChatRow drops that row alone and tells every view once', () => {
  resetChatLog();
  const [a, b, c] = ['a', 'b', 'c'].map((text) => appendChatRow({ role: 'user', text }));
  let told = 0;
  const stop = onChatLog(() => { told++; });
  assert.equal(removeChatRow(b.id), true);
  assert.deepEqual(chatLog().map((r) => r.id), [a.id, c.id]);
  assert.equal(removeChatRow(b.id), false, 'gone already');
  assert.equal(told, 1);
  stop();
});

test('the panel takes a trimmed row\'s card away as any row leaves, and rebuilds none of the others', async () => {
  stubDom();
  const { renderChatLog } = await import('../../../js/ui/chat/transcript.js');
  const { LEAVING_CLASS } = await import('../../../js/ui/motion/enterLeave.js');
  resetChatLog();
  const transcript = makeEl();
  const rows = ['a', 'b', 'c'].map((text) => appendChatRow({ role: 'assistant', text }));
  renderChatLog(transcript, chatLog());
  const cards = rowsOf(transcript);
  assert.equal(cards.length, 3);
  removeChatRow(rows[0].id);
  renderChatLog(transcript, chatLog());
  assert.equal(transcript.querySelector(`[data-row="${rows[0].id}"]`), null, 'the card no longer stands for a row');
  assert.ok(cards[0].classList.contains(LEAVING_CLASS) || !transcript.children.includes(cards[0]), 'it leaves, or has left');
  assert.equal(transcript.querySelector(`[data-row="${rows[1].id}"]`), cards[1], 'the others are the same cards');
  assert.equal(transcript.querySelector(`[data-row="${rows[2].id}"]`), cards[2]);
});

// The real persistence over a store that holds one project's saved chat.
const persistenceFor = (app, saveChats) => {
  const saved = { p2: { messages: [{ role: 'user', text: 'saved for p2' }] } };
  const persistence = createChatPersistence({ app, getSettings: () => ({ saveChats }),
    store: { load: async (id) => saved[id] || null, save: async () => {}, remove: async () => {}, clear: async () => {} } });
  app.chatPersistence = persistence;
  return persistence;
};

test('chats not saved (the default): its own rows come back though the project changed meanwhile', async (t) => {
  mockClock(t);
  for (const ending of ['the host stops sharing', 'the pairing ends']) {
    const { app, ctl, off, entry } = guest();
    try {
      persistenceFor(app, false);
      appendChatRow({ role: 'user', text: 'mine' });
      appendChatRow({ role: 'assistant', text: 'my answer' });
      ctl.emit('chat', { on: true });
      entry(1, 'the host\'s');
      app.storage.activeId = 'p2';
      if (ending === 'the pairing ends') ctl.set({ status: 'ended' }); else ctl.emit('chat', { on: false });
      await runOut(t);
      assert.deepEqual(chatLog().map((r) => r.text), ['mine', 'my answer'], ending);
    } finally { off(); }
  }
});

test('chats saved: the project opened meanwhile brings its own saved chat instead', async (t) => {
  mockClock(t);
  const { app, ctl, off, entry } = guest();
  t.after(off);
  const persistence = persistenceFor(app, true);
  appendChatRow({ role: 'user', text: 'mine' });
  ctl.emit('chat', { on: true });
  entry(1, 'the host\'s');
  app.storage.activeId = 'p2';
  ctl.emit('chat', { on: false });
  await runOut(t);
  await persistence.flush();
  assert.deepEqual(chatLog().map((r) => r.text), ['saved for p2']);
});

test('chats saved, the same project still open: its own rows return, nothing reloaded', async (t) => {
  mockClock(t);
  const { app, ctl, off } = guest();
  t.after(off);
  persistenceFor(app, true);
  appendChatRow({ role: 'user', text: 'mine' });
  ctl.emit('chat', { on: true });
  ctl.emit('chat', { on: false });
  await runOut(t);
  assert.deepEqual(chatLog().map((r) => r.text), ['mine']);
});

test('while the host\'s chat shows, Clear is refused with why: the host\'s rows, their ids and its own set aside all stay', (t) => {
  const { app, ctl, off, entry, cleared } = guest();
  t.after(off);
  appendChatRow({ role: 'user', text: 'mine' });
  assert.equal(chatClearLock(), '');
  ctl.emit('chat', { on: true });
  entry(1, '…', { pending: true });
  const why = clearSharedConversation(app);
  assert.match(why, /^Studio shares its assistant chat, so only the host can clear it$/);
  assert.equal(why, chatClearLock());
  assert.deepEqual(cleared, [], 'its own conversation is not wiped');
  assert.deepEqual(chatLog().map((r) => r.text), ['…'], 'the host\'s rows stay');
  entry(1, 'answered');
  assert.deepEqual(chatLog().map((r) => [r.text, r.pending]), [['answered', false]], 'and a later update finds its row');
  ctl.emit('chat', { on: false });
  assert.deepEqual(chatLog().map((r) => r.text), ['mine'], 'its own transcript returns whole');
  assert.equal(clearSharedConversation(app), '', 'and is its own to clear again');
  assert.deepEqual([chatLog().length, cleared.length], [0, 1]);
});
