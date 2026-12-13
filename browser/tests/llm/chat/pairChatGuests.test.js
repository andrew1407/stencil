// What a guest's message may do through the host's assistant (js/llm/chat/pairChat.js, contracts/pair §6c):
// its access as it is answered, only on a shared project, only picture edits, never as the host's own
// words, never variants, never a question for the host nor an answer to one; an error row's words stay on
// the host; a guest's own pending row is not set aside.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import REGISTRY from '../../../../common/config/llm/opRegistry.json' with { type: 'json' };
import { appendChatRow, chatLog, resetChatLog, runLoggedChatTurn, sharedChatController, forgetChatController } from '../../../js/llm/chat/session.js';
import { wirePairChat } from '../../../js/llm/chat/pairChat.js';
import { guestOpsNote, unsharedNote, viewerGuestNote } from '../../../js/llm/chat/pairTurns.js';
import { fakePairCtl, pairChatApp } from '../../helpers/pairChatRig.js';
import { mockClock, runOut } from '../../helpers/timers.js';
import { createChatController, GUEST_TURN_MARK } from '../../../js/llm/chat/controller.js';
import { GUEST_ASK_NOTE } from '../../../js/llm/chat/respond.js';

const fakeCtl = (state = {}) => fakePairCtl({ role: 'host', status: 'hosting', chatShare: true, ...state });
const OK = async () => ({ ok: true });
const hosting = (peers, appPatch = {}) => {
  const { app, asked } = pairChatApp({ app: appPatch });
  const ctl = fakeCtl({ peers });
  const off = wirePairChat(app, ctl, { probe: OK });
  ctl.set({});
  const post = (id, text) => new Promise((done) => ctl.emit('chatPost', { guest: { id, name: 'stale', access: 'edit' }, text, done }));
  return { app, ctl, asked, post, off };
};

test('a guest is answered with the access it has when its turn comes, not the one it posted with', async (t) => {
  const h = hosting([{ id: 'g2', name: 'Ann', access: 'view' }]);
  t.after(h.off);
  await h.post('g2', 'crop it');
  assert.deepEqual(h.asked[0].refuseEdits.judge(), { ops: [], note: viewerGuestNote('Ann') }, 'made a viewer while it waited');
});

test('a guest gone before its turn is not answered, and its place is given back', async (t) => {
  const h = hosting([]);
  t.after(h.off);
  await h.post('g9', 'crop it');
  assert.equal(h.asked.length, 0);
  assert.equal(chatLog().length, 0, 'no row for a guest that left');
});

test('with the editor on a project the host does not share, a guest\'s message changes nothing', async (t) => {
  const h = hosting([{ id: 'g2', name: 'Ann', access: 'edit' }], { activeProjectId: 'private' });
  t.after(h.off);
  await h.post('g2', 'crop it');
  assert.deepEqual(h.asked[0].refuseEdits.judge(), { ops: [], note: unsharedNote('Ann') });
});

test('an error row crosses as plain words: the host\'s provider and endpoint stay on the host', (t) => {
  const h = hosting([]);
  t.after(h.off);
  const row = appendChatRow({ role: 'assistant', text: 'Ollama at http://10.0.0.5:11434: connection refused', error: true });
  const sent = h.ctl.entries.find((e) => e.id === row.id);
  assert.equal(sent.text, 'The host\'s assistant could not answer.');
});

// The real controller over a model that answers with `plan`: which ops ran, and what the user-text guard reads.
const turnWith = async (plan, refuseEdits) => {
  const ran = [];
  let typed = '';
  const stencil = { imageSize: null, lines: [], rotateLeft: () => ran.push('rotate'), connections: [] };
  const controller = createChatController({
    stencil, getClient: () => ({ chat: async () => JSON.stringify({ version: 1, reply: 'done', ...plan }) }),
    loadImage: async () => {}, openIncognito: (url) => { ran.push(`openUrl ${url}`); },
  });
  const entry = await controller.send('open https://example.org/a.png and turn it', { refuseEdits });
  typed = entry.warnings.join(' | ');
  return { ran, entry, typed };
};

test('a guest\'s plan naming an op outside chat.guestOps is refused whole, saying so', async () => {
  const peer = { peer: true, judge: () => ({ ops: PAIR.chat.guestOps, note: guestOpsNote('Ann') }) };
  const mixed = await turnWith({ actions: [{ op: 'rotate', dir: 'left' }, { op: 'theme', mode: 'dark' }] }, peer);
  assert.deepEqual(mixed.ran, [], 'not even the allowed action of a refused plan runs');
  assert.match(mixed.typed, /can only edit the shared picture/);
  assert.deepEqual(mixed.entry.results, []);
});

// The allow-list against the registry, not against itself: an op that leaves the picture can never join it.
test('every op a guest may ask for edits the picture only: no setting, capability, address, path or name', () => {
  const OUTWARD = ['url', 'path', 'server', 'name', 'address'];
  assert.ok(PAIR.chat.guestOps.length > 0);
  for (const name of PAIR.chat.guestOps) {
    const op = REGISTRY.ops.find((o) => o.name === name && o.profiles.includes('editor'));
    assert.ok(op, `${name} is an editor op of the registry`);
    assert.ok(!op.flags.editorSetting && !op.flags.consoleSetting && !op.flags.deferred, `${name} is no setting`);
    assert.equal(op.requires, undefined, `${name} needs no host capability`);
    assert.deepEqual(Object.keys(op.keys).filter((k) => OUTWARD.includes(k)), [], `${name} takes nothing that points outward`);
  }
});

test('a guest\'s words are never the host\'s own: a URL it typed opens nothing', async () => {
  const plan = { actions: [{ op: 'openUrl', url: 'https://example.org/a.png' }] };
  const blocked = /not a URL you gave/;
  await assert.rejects(turnWith(plan, { peer: true, judge: () => ({ ops: [...PAIR.chat.guestOps, 'openUrl'], note: 'n' }) }), blocked, 'the echo guard reads no guest text');
  const own = await turnWith(plan, '').then(() => null, (e) => e);
  assert.ok(!own || !blocked.test(own.message), 'the same words typed by the host do pass the guard');
});

test('as guest, a row still waiting on its own answer is not set aside to wait forever', (t) => {
  resetChatLog();
  const app = { storage: { activeId: 'p1' }, activeProjectId: 'p1' };
  const ctl = fakeCtl({ role: 'guest', status: 'joined' });
  const off = wirePairChat(app, ctl, { probe: OK });
  t.after(off);
  appendChatRow({ role: 'user', text: 'mine' });
  appendChatRow({ role: 'assistant', text: '…', pending: true });
  ctl.emit('chat', { on: true });
  ctl.emit('chat', { on: false });
  assert.deepEqual(chatLog().map((r) => [r.text, !!r.pending]), [['mine', false]]);
});

const GUEST = { peer: true, judge: () => ({ ops: PAIR.chat.guestOps, note: guestOpsNote('Ann') }) };
const ASK = { question: 'Which tint?', mode: 'single', options: [{ label: 'Sepia' }, { label: 'Mono' }] };

test('a guest\'s plan carrying variants is refused whole, even of allowed ops: they render beside the host\'s picture', async () => {
  const { ran, typed, entry } = await turnWith({ variants: [{ label: 'Left', actions: [{ op: 'rotate', dir: 'left' }] }] }, GUEST);
  assert.deepEqual([ran, entry.results], [[], []]);
  assert.match(typed, /can only edit the shared picture/);
});

// Each answer in turn; `seen` holds the user messages each model call was replayed.
const asking = (answers) => {
  const seen = [];
  const controller = createChatController({
    stencil: { imageSize: null, lines: [], rotateLeft() {}, connections: [] },
    getClient: () => ({ chat: async ({ messages }) => { seen.push(messages.filter((m) => m.role === 'user').map((m) => m.text)); return JSON.stringify({ version: 1, reply: 'ok', ...answers.shift() }); } }),
    loadImage: async () => {},
  });
  return { controller, seen };
};

test('a guest\'s turn raises no choice card for the host, and says why', async () => {
  const { controller } = asking([{ ask: ASK }, { ask: ASK }]);
  const guest = await controller.send('make it moody', { refuseEdits: GUEST });
  assert.equal(guest.ask, null);
  assert.ok(guest.warnings.includes(GUEST_ASK_NOTE));
  const host = await controller.send('make it moody');
  assert.equal(host.ask?.question, 'Which tint?', 'the host\'s own turn still asks');
});

test('a guest\'s message under the host\'s open card reaches the model as a new request, never the answer', async () => {
  const { controller, seen } = asking([{ ask: ASK }, {}]);
  await controller.send('tint it');
  await controller.send('Sepia', { refuseEdits: GUEST });
  assert.deepEqual(seen[1], ['tint it', `${GUEST_TURN_MARK}Sepia`]);
});

test('a guest\'s message waiting on the host\'s own turn is answered as that turn ends', async (t) => {
  mockClock(t);
  resetChatLog();
  const app = { storage: { activeId: 'p1' }, activeProjectId: 'p1' };
  forgetChatController(app);
  let release;
  const turns = [];   // each turn as the model is asked, and as it answers
  const held = new Promise((r) => { release = r; });
  sharedChatController(app, { create: () => ({ busy: false, send: async (text) => {
    turns.push(`asked ${text}`);
    if (text === 'mine') await held;
    turns.push(`answered ${text}`);
    return { reply: 'ok', warnings: [], results: [] };
  } }) });
  const ctl = fakeCtl({ peers: [{ id: 'g1', name: 'Ann', access: 'edit' }] });
  const off = wirePairChat(app, ctl, { probe: OK });
  t.after(off);
  ctl.set({});
  const own = runLoggedChatTurn(sharedChatController(app), 'mine', {});
  const answered = new Promise((done) => ctl.emit('chatPost', { guest: { id: 'g1', name: 'Ann', access: 'edit' }, text: 'theirs', done }));
  await runOut(t);
  assert.deepEqual(turns, ['asked mine'], 'the guest waits while the host\'s turn runs, however long');
  release();
  await own;
  await answered;
  assert.deepEqual(turns, ['asked mine', 'answered mine', 'asked theirs', 'answered theirs']);
});
