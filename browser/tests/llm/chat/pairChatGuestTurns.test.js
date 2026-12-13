// A guest's turn on the host (js/llm/chat/pairTurns.js + respond.js, contracts/pair §6c): stopped when sharing
// stops, the pairing ends or its guest goes, and by the host's Stop; judged as its answer lands; never re-run as
// the host's own; adopting none of the host's attachments; told nothing of the host's servers, projects or files.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { chatLog, peerTurnInFlight, runLoggedChatTurn, stopChatTurn } from '../../../js/llm/chat/session.js';
import { wirePairChat } from '../../../js/llm/chat/pairChat.js';
import { goneNote, unsharedNote, viewerGuestNote } from '../../../js/llm/chat/pairTurns.js';
import { createChatController } from '../../../js/llm/chat/controller.js';
import { fakePairCtl, pairChatApp, until } from '../../helpers/pairChatRig.js';
import { mockClock, runOut } from '../../helpers/timers.js';

const ANN = { id: 'g2', name: 'Ann', access: 'edit' };
// A model that answers once released, aborting with the turn's signal as a provider's fetch does.
const heldModel = (plan) => {
  const calls = [];
  let release = null;
  const chat = ({ system, messages, signal }) => new Promise((resolve, reject) => {
    calls.push({ system, messages });
    release = () => resolve(JSON.stringify({ version: 1, reply: 'done', actions: [], ...plan }));
    signal?.addEventListener('abort', () => reject(Object.assign(new Error('aborted'), { name: 'AbortError' })));
  });
  return { calls, chat, release: () => release?.() };
};
// The host with the real chat controller over `model`; `ran` records each op the plan reached.
const hostWith = (model, { peers = [ANN] } = {}) => {
  const ran = [];
  const { app, ctrl: real } = pairChatApp({ real: () => createChatController({
    stencil: { imageSize: null, lines: [], connections: [], rotateLeft: () => ran.push('rotate') },
    getClient: () => ({ chat: model.chat }), loadImage: async (url, name) => { ran.push(`load ${name}`); },
  }) });
  const ctl = fakePairCtl({ role: 'host', status: 'hosting', chatShare: true, peers: peers.map((p) => ({ ...p })) });
  const off = wirePairChat(app, ctl, { probe: async () => ({ ok: true }) });
  ctl.set({});
  let freed = 0;
  const post = (text, guest = ANN) => ctl.emit('chatPost', { guest, text, done: () => { freed += 1; } });
  return { app, ctl, off, ran, real, post, freed: () => freed };
};
const lastAnswer = () => chatLog().filter((r) => r.role === 'assistant').at(-1);

for (const [why, end] of [
  ['sharing stops', (h) => h.ctl.set({ chatShare: false })],
  ['the pairing ends', (h) => h.ctl.set({ status: 'ended', peers: [] })],
  ['its guest leaves', (h) => h.ctl.set({ peers: [] })],
]) {
  test(`a guest's turn running when ${why} is stopped, its place given back`, async (t) => {
    const model = heldModel({ actions: [{ op: 'rotate', dir: 'left' }] });
    const h = hostWith(model);
    t.after(h.off);
    h.post('turn it');
    assert.ok(await until(() => model.calls.length === 1));
    assert.equal(peerTurnInFlight(), true);
    end(h);
    assert.ok(await until(() => h.freed() === 1));
    mockClock(t);
    model.release();
    await runOut(t);
    assert.deepEqual(h.ran, [], 'nothing it would have changed was applied');
    assert.equal(lastAnswer().text, 'Stopped.');
    assert.equal(lastAnswer().retryText, '', 'no Retry re-runs a guest\'s message as the host\'s own');
    assert.equal(peerTurnInFlight(), false);
  });
}

test('the host\'s Stop stops a guest\'s turn; with none running there is nothing to stop', async (t) => {
  const model = heldModel({});
  const h = hostWith(model);
  t.after(h.off);
  assert.equal(stopChatTurn(), false);
  h.post('look');
  assert.ok(await until(() => model.calls.length === 1));
  assert.equal(stopChatTurn(), true);
  assert.ok(await until(() => h.freed() === 1));
  assert.equal(lastAnswer().text, 'Stopped.');
});

test('a guest made a viewer while its answer is coming changes nothing, and says so', async (t) => {
  const model = heldModel({ actions: [{ op: 'rotate', dir: 'left' }] });
  const h = hostWith(model);
  t.after(h.off);
  h.post('turn it');
  assert.ok(await until(() => model.calls.length === 1));
  h.ctl.set({ peers: [{ ...ANN, access: 'view' }] });
  model.release();
  assert.ok(await until(() => h.freed() === 1));
  assert.deepEqual(h.ran, []);
  assert.match(lastAnswer().text, new RegExp(viewerGuestNote('Ann').slice(0, 30)));
});

test('the editor switched to an unshared project during the model call: the guest\'s plan lands on nothing', async (t) => {
  const model = heldModel({ actions: [{ op: 'rotate', dir: 'left' }] });
  const h = hostWith(model);
  t.after(h.off);
  h.post('turn it');
  assert.ok(await until(() => model.calls.length === 1));
  h.app.activeProjectId = 'private';
  model.release();
  assert.ok(await until(() => h.freed() === 1));
  assert.deepEqual(h.ran, [], 'the private project is untouched');
  assert.match(lastAnswer().text, new RegExp(unsharedNote('Ann').slice(0, 30)));
});

test('a guest gone as its answer lands, before the pairing said so, is judged gone: nothing changes', async (t) => {
  const model = heldModel({ actions: [{ op: 'rotate', dir: 'left' }] });
  const h = hostWith(model);
  t.after(h.off);
  h.post('turn it');
  assert.ok(await until(() => model.calls.length === 1));
  h.ctl.state.peers = [];   // no change event yet: the turn still runs
  model.release();
  assert.ok(await until(() => h.freed() === 1));
  assert.deepEqual(h.ran, []);
  assert.match(lastAnswer().text, new RegExp(goneNote('Ann')));
});

test('a guest\'s turn adopts none of the host\'s last-turn pictures; the host\'s own next turn still does', async (t) => {
  const answers = [{}, { actions: [{ op: 'rotate', dir: 'left' }] }, { actions: [{ op: 'rotate', dir: 'left' }] }];
  const model = { chat: async () => JSON.stringify({ version: 1, reply: 'ok', actions: [], ...answers.shift() }) };
  const h = hostWith(model);
  t.after(h.off);
  h.real.addImageDataUrl('data:image/png;base64,iVBORw0KGgo=', 'host-secret.png');
  await runLoggedChatTurn(h.real, 'just look', {});
  h.post('turn it');
  assert.ok(await until(() => h.freed() === 1));
  assert.ok(!h.ran.includes('load host-secret.png'), 'the guest\'s plan did not open the host\'s picture');
  assert.deepEqual(h.ran, ['rotate']);
  await runLoggedChatTurn(h.real, 'turn it', {});
  assert.ok(h.ran.includes('load host-secret.png'), 'the host\'s own editing plan adopts its picture, as before');
});

test('a guest\'s turn is told none of the host\'s servers, projects or files; the host\'s own turns still see them', async (t) => {
  const secret = { actions: [{ op: 'openProject', name: 'Payroll 2026' }, { op: 'connect', server: 'https://vault.example' }] };
  const answers = [secret, {}, {}];
  const seen = [];
  const model = { chat: async (req) => { seen.push(JSON.stringify(req)); return JSON.stringify({ version: 1, reply: 'ok', actions: [], ...answers.shift() }); } };
  const h = hostWith(model);
  t.after(h.off);
  h.real.attachments.push({ name: 'holiday.mov', kind: 'video', use: 'working', frames: [] });
  await runLoggedChatTurn(h.real, 'open my payroll', {}).catch(() => {});
  h.post('what is on the host?');
  assert.ok(await until(() => h.freed() === 1));
  const guestTurn = seen[1];
  for (const word of ['Payroll 2026', 'vault.example', 'holiday.mov']) assert.ok(!guestTurn.includes(word), `the guest's turn names ${word}`);
  assert.ok(guestTurn.includes('open my payroll'), 'the shared transcript\'s own words still go');
  await runLoggedChatTurn(h.real, 'again', {});
  assert.ok(seen[2].includes('Payroll 2026') && seen[2].includes('holiday.mov'), 'the host\'s own turn replays its plans');
});

test('a guest named as the host is marked as a guest wherever the shared chat shows it, inside the name cap', async (t) => {
  const model = { chat: async () => JSON.stringify({ version: 1, reply: 'ok', actions: [] }) };
  const long = 'S'.repeat(PAIR.caps.maxNameChars);
  const h = hostWith(model, { peers: [{ id: 'g3', name: ' studio', access: 'edit' }, { id: 'g4', name: long, access: 'edit' }] });
  t.after(h.off);
  h.ctl.displayName = () => 'Studio';
  h.post('hi', { id: 'g3', name: ' studio' });
  h.post('hey', { id: 'g4', name: long });
  assert.ok(await until(() => h.freed() === 2));
  const users = chatLog().filter((r) => r.role === 'user');
  assert.equal(users[0].by, ' studio (guest)');
  assert.equal(users[1].by, long, 'a name unlike the host\'s is left as it is');
  h.ctl.displayName = () => long;
  h.post('again', { id: 'g4', name: long });
  assert.ok(await until(() => h.freed() === 3));
  const by = chatLog().filter((r) => r.role === 'user').at(-1).by;
  assert.ok(by.endsWith(' (guest)') && [...by].length === PAIR.caps.maxNameChars, by);
  assert.equal(h.ctl.entries.findLast((e) => e.role === 'user').by, by, 'and so it crosses to every guest');
});
