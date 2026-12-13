// The host's transcript while it shares and the guest's once it ends (js/llm/chat/pairChat.js + persistence.js,
// contracts/pair §6c): what sharing adds is held to caps.maxChatEntries, its own rows from before kept; a project
// opened meanwhile brings its saved chat back; and the wiring's dispose puts a guest's own transcript back.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { appendChatRow, chatLog, onChatLog } from '../../../js/llm/chat/session.js';
import { wirePairChat } from '../../../js/llm/chat/pairChat.js';
import { setSharedAssistant, sharedAssistant } from '../../../js/llm/chat/hostAssistant.js';
import { createChatPersistence } from '../../../js/llm/chat/persistence.js';
import { fakePairCtl, pairChatApp } from '../../helpers/pairChatRig.js';
import { mockClock, runOut } from '../../helpers/timers.js';

const CAP = PAIR.caps.maxChatEntries;
const OK = async () => ({ ok: true });

test('as host, what sharing adds is held to the last caps.maxChatEntries; its rows from before stay, no guest restarted', (t) => {
  const { app } = pairChatApp();
  const ctl = fakePairCtl({ role: 'host', status: 'hosting' });
  const off = wirePairChat(app, ctl, { probe: OK });
  t.after(off);
  const before = ['mine 1', 'mine 2'].map((text) => appendChatRow({ role: 'user', text }));
  ctl.set({ chatShare: true });
  let most = 0;
  const stop = onChatLog((rows) => { most = Math.max(most, rows.length); });
  for (let i = 1; i <= CAP * 2; i++) appendChatRow({ role: i % 2 ? 'user' : 'assistant', text: `shared ${i}`, ...(i % 2 ? { by: 'Ann' } : {}) });
  stop();
  const texts = chatLog().map((r) => r.text);
  assert.equal(chatLog().length, 2 + CAP);
  assert.ok(most <= 2 + CAP + 1, `never more than the cap and the one arriving (${most})`);
  assert.deepEqual(texts.slice(0, 2), ['mine 1', 'mine 2'], 'its own rows from before are its project\'s, kept');
  assert.equal(texts.at(-1), `shared ${CAP * 2}`);
  assert.equal(texts[2], `shared ${CAP + 1}`, 'the oldest shared ones left');
  assert.equal(ctl.shared.length, 1, 'a trim restarts no guest\'s transcript: each holds the same last entries');
  assert.equal(ctl.entries.at(-1).text, `shared ${CAP * 2}`);
  assert.deepEqual(before.map((r) => chatLog().includes(r)), [true, true]);
});

const savedChats = (app) => {
  const saved = { p2: { messages: [{ role: 'user', text: 'saved for p2' }] } };
  app.chatPersistence = createChatPersistence({ app, getSettings: () => ({ saveChats: true }),
    store: { load: async (id) => saved[id] || null, save: async () => {}, remove: async () => {}, clear: async () => {} } });
  return app.chatPersistence;
};

test('as host, a project opened while it shared brings its own saved chat back once sharing stops', async (t) => {
  mockClock(t);
  const { app } = pairChatApp({ controller: { clearConversation() {}, seedHistory() {} } });
  const persistence = savedChats(app);
  const ctl = fakePairCtl({ role: 'host', status: 'hosting' });
  const off = wirePairChat(app, ctl, { probe: OK });
  t.after(off);
  appendChatRow({ role: 'user', text: 'mine' });
  ctl.set({ chatShare: true });
  appendChatRow({ role: 'user', text: 'a guest\'s', by: 'Ann' });
  app.storage.activeId = 'p2';
  ctl.set({ chatShare: false });
  await runOut(t);
  await persistence.flush();
  assert.deepEqual(chatLog().map((r) => r.text), ['saved for p2']);
});

test('the hold says whether it reopened a project opened meanwhile; on the same one it did not', () => {
  const { app } = pairChatApp({ controller: { clearConversation() {}, seedHistory() {} } });
  const persistence = savedChats(app);
  assert.equal(persistence.hold(true), false);
  assert.equal(persistence.hold(false), false, 'released on the project it began on');
  persistence.hold(true);
  app.storage.activeId = 'p2';
  assert.equal(persistence.hold(false), true);
  assert.equal(persistence.hold(false), false, 'a release with no hold reopens nothing');
});

test('as guest, the wiring\'s dispose puts its own transcript back, releases the hold and frees its assistant', () => {
  const { app } = pairChatApp();
  const held = [];
  app.chatPersistence = { hold: (on) => { held.push(on); return false; }, projectOpened() {} };
  const ctl = fakePairCtl({ role: 'guest', status: 'joined' });
  const off = wirePairChat(app, ctl, { probe: OK });
  appendChatRow({ role: 'user', text: 'mine' });
  ctl.emit('chat', { on: true });
  ctl.emit('chat', { entry: { id: 1, role: 'assistant', text: 'the host\'s', by: '', pending: false } });
  assert.notEqual(sharedAssistant(), null);
  off();
  assert.deepEqual(chatLog().map((r) => r.text), ['mine']);
  assert.deepEqual(held, [true, false]);
  assert.equal(sharedAssistant(), null);
  assert.deepEqual(Object.values(ctl.subs).map((s) => s.size), [0, 0, 0], 'every listener it added is gone');
  ctl.emit('chat', { on: true });
  assert.deepEqual(chatLog().map((r) => r.text), ['mine'], 'and it hears nothing more');
  setSharedAssistant(null);
});
