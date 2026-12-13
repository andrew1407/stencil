// Restoring a persisted chat (js/llm/chat/persistence.js): removal cleanup, a silent server-push
// failure, the scripting surface, and what this build writes. From chatPersistence.test.js.
import { test, beforeEach } from 'node:test';
import assert from 'node:assert';

import { installMemoryStorage } from '../../helpers/memoryStorage.js';
import {
  makeStore, makeConn, makePersistApp, enabledSettings, disabledSettings,
} from '../../helpers/chatStoreRig.js';

const mem = installMemoryStorage()._map;

const { createChatPersistence, wireChatPersistence } = await import('../../../js/llm/chat/persistence.js');
const { createChatStore, buildChatDoc } = await import('../../../js/llm/chat/store.js');
const {
  appendChatRow, clearChatLog, chatLog, resetChatLog, forgetChatController, peekChatController,
  clearSharedConversation, runLoggedChatTurn,
} = await import('../../../js/llm/chat/session.js');
const { whilePlanRuns } = await import('../../../js/llm/chat/turn.js');

let conn;
const makeApp = (opts) => makePersistApp(opts, () => conn);

beforeEach(() => {
  resetChatLog();
  conn = makeConn();
});
test('project removal / clear-all clean up stored chats regardless of the toggle', async () => {
  const store = makeStore();
  store._map.set('p_1', buildChatDoc([{ role: 'user', text: 'x' }], 1));
  store._map.set('p_2', buildChatDoc([{ role: 'user', text: 'y' }], 1));
  const app = makeApp();
  const chat = createChatPersistence({ app, store, getSettings: disabledSettings });
  await chat.projectRemoved('p_1');
  assert.ok(!store._map.has('p_1'));
  assert.ok(store._map.has('p_2'));
  await chat.allProjectsCleared();
  assert.strictEqual(store._map.size, 0);
  forgetChatController(app);
});

test('server push failures degrade silently (the local copy still lands)', async () => {
  const store = makeStore();
  conn = makeConn();
  conn.putFile = async () => { throw new Error('network down'); };
  const app = makeApp({
    activeId: 'p_1',
    meta: { p_1: { address: 'http://srv:8090', remoteId: 'r_9' } },
  });
  const chat = createChatPersistence({ app, store, getSettings: enabledSettings, now: () => 1 });
  appendChatRow({ role: 'user', text: 'hi' });
  await chat.flush();   // must not reject
  assert.ok(store._map.has('p_1'));
  forgetChatController(app);
});

// The panel publishes app.chat on stencil:ready, before index.js wires persistence —
// sharing the property silently broke stencil.prompt() / stencil.chat.*.
test('wiring persistence does not replace the panel scripting surface', async () => {
  const store = makeStore();
  const app = makeApp({ activeId: 'p_1' });
  // What panel.js installs on stencil:ready.
  const panel = { open() {}, close() {}, isOpen: () => false, dock() {}, prompt: async () => ({}) };
  app.chat = panel;

  const chat = wireChatPersistence(app, { store, getSettings: disabledSettings });

  assert.strictEqual(app.chat, panel, 'the panel surface survives the persistence wiring');
  assert.strictEqual(app.chatPersistence, chat, 'persistence lands on its own namespace');
  assert.strictEqual(typeof app.chatPersistence.projectOpened, 'function');
  forgetChatController(app);
});

// The §12 doc rides the .stencil file and the server's `chat` file kind, so a doc another surface built from
// its MODEL history must restore as a conversation — no continuation note, no raw plan — and seed the replay.
test('an old-style document with internal turns restores clean, both sides', async () => {
  const { CONTINUATION_NOTE } = await import('../../../js/llm/chat/store.js');
  const store = makeStore();
  // Exactly what a surface serialising its MODEL history produces (the desktop's bug):
  // the interim round-1 reply, the raw plans, and §7's continuation note.
  store._map.set('p_dirty', {
    version: 1,
    savedAt: 7,
    messages: [
      { role: 'user', text: 'make a page and outline the subject' },
      { role: 'assistant', text: '{"version":1,"reply":"Loading the page…","actions":[{"op":"blank","color":"#ffffff"}]}' },
      { role: 'user', text: CONTINUATION_NOTE },
      { role: 'assistant', text: '{"version":1,"reply":"Outlined the subject.","actions":[]}' },
      { role: 'assistant', text: 'Outlined the subject.' },
    ],
  });
  const app = makeApp({ activeId: 'p_dirty' });
  const chat = createChatPersistence({ app, store, getSettings: enabledSettings });
  await chat.projectOpened('p_dirty');
  await chat.flush();
  // The transcript reads as a conversation — the machinery is gone.
  assert.deepStrictEqual(chatLog().map((r) => ({ role: r.role, text: r.text })), [
    { role: 'user', text: 'make a page and outline the subject' },
    { role: 'assistant', text: 'Outlined the subject.' },
  ]);
  // …and so does the replay history seeded from it: the model is never handed its own
  // continuation note back as if the user had typed it.
  const ctrl = peekChatController(app);
  assert.deepStrictEqual(ctrl.history, [
    { role: 'user', text: 'make a page and outline the subject', restored: true },
    { role: 'assistant', text: 'Outlined the subject.', restored: true },
  ]);
  assert.ok(!JSON.stringify(ctrl.history).includes('The working image is now'));
  forgetChatController(app);
});

// A → B → A while A's saved chat is still loading: both restores of A find A active again.
test('a project left and reopened mid-load restores its chat once, not twice', async () => {
  const store = makeStore();
  store._map.set('p_a', buildChatDoc([{ role: 'user', text: 'hello' }, { role: 'assistant', text: 'hi' }], 1));
  const gates = [];
  const load = store.load.bind(store);
  store.load = (id) => new Promise((resolve) => gates.push(() => resolve(load(id))));
  const app = makeApp({ activeId: 'p_a' });
  const chat = createChatPersistence({ app, store, getSettings: enabledSettings });
  const first = chat.projectOpened('p_a');
  app.storage.activeId = 'p_b';
  const second = chat.projectOpened('p_b');
  app.storage.activeId = 'p_a';
  const third = chat.projectOpened('p_a');
  for (const open of gates) open();
  await Promise.all([first, second, third]);
  await chat.flush();
  assert.deepStrictEqual(chatLog().map((r) => r.text), ['hello', 'hi']);
  assert.strictEqual(store._map.get('p_a').messages.length, 2, 'and nothing doubled was saved');
  forgetChatController(app);
});

// llm-contract §7: the user opening another project mid-turn stops it (saving on or off); the plan's own switch does not.
test('a project the user opens mid-turn stops the turn; one the plan opens does not', async () => {
  const app = makeApp({ activeId: 'p_1' });
  const chat = createChatPersistence({ app, store: makeStore(), getSettings: disabledSettings });
  let aborted = 0;
  const controller = {
    send: (_t, { signal }) => new Promise((resolve) => {
      signal.addEventListener('abort', () => { aborted++; resolve({ reply: 'late', warnings: [], results: [] }); });
      whilePlanRuns(async () => chat.projectOpened('p_plan')).then(() => {
        assert.strictEqual(aborted, 0, 'the plan\'s own openProject leaves the turn running');
        chat.projectOpened('p_user');
        resolve({ reply: 'ran on', warnings: [], results: [] });
      });
    }),
  };
  await runLoggedChatTurn(controller, 'hi');
  assert.strictEqual(aborted, 1);
  forgetChatController(app);
});
