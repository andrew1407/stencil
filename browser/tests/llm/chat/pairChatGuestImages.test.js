// The pictures a guest's turn shows the host's assistant (js/llm/chat/controller.js + respond.js, contracts/pair
// §6c): the editor's snapshot only while it shows a project the host shares, never an earlier picture of the
// host's, and always the guest's own posted ones.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { runLoggedChatTurn } from '../../../js/llm/chat/session.js';
import { wirePairChat } from '../../../js/llm/chat/pairChat.js';
import { createChatController } from '../../../js/llm/chat/controller.js';
import { fakePairCtl, keepPictures, pairChatApp, until } from '../../helpers/pairChatRig.js';

const ANN = { id: 'g2', name: 'Ann', access: 'edit' };
const GUEST_PIC = new Uint8Array([1, 2, 3]);
// The host with the real controller; each model call's messages kept, each snapshot named by its turn.
const host = ({ active = 'p1' } = {}) => {
  const asked = [];
  let shot = 0;
  const { app, ctrl } = pairChatApp({ app: { activeProjectId: active }, real: () => createChatController({
    stencil: { imageSize: { width: 10, height: 10 }, lines: [], connections: [] },
    workingSnapshot: async () => `data:image/png;base64,SNAP${++shot}`, edgeMap: async () => '',
    getClient: () => ({ chat: async ({ messages }) => { asked.push(messages); return JSON.stringify({ version: 1, reply: 'ok', actions: [] }); } }),
    loadImage: async () => {},
  }) });
  const ctl = fakePairCtl({ role: 'host', status: 'hosting', chatShare: true, peers: [ANN] });
  const off = wirePairChat(app, ctl, { probe: async () => ({ ok: true }), prepare: keepPictures });
  ctl.set({});
  let freed = 0;
  const post = (images = []) => ctl.emit('chatPost', { guest: ANN, text: 'what is it?', images, done: () => { freed += 1; } });
  return { app, ctrl, asked, off, post, freed: () => freed };
};
const imagesOf = (messages) => messages.map((m) => (m.images || []).map((i) => i.data));

test('a guest\'s turn on a shared project sees its snapshot, and the guest\'s own pictures with it', async (t) => {
  const h = host();
  t.after(h.off);
  h.post([{ type: 'image/png', bytes: GUEST_PIC }]);
  assert.ok(await until(() => h.freed() === 1));
  assert.deepEqual(imagesOf(h.asked[0]), [['SNAP1', Buffer.from(GUEST_PIC).toString('base64')]]);
});

test('with the editor on an unshared project, or on none, a guest\'s turn sees no snapshot; the host\'s own still does', async () => {
  for (const active of ['private', null]) {
    const h = host({ active });
    try {
      h.post([{ type: 'image/png', bytes: GUEST_PIC }]);
      assert.ok(await until(() => h.freed() === 1));
      assert.deepEqual(imagesOf(h.asked[0]), [[Buffer.from(GUEST_PIC).toString('base64')]], `editor on ${active}: only the guest's own`);
      await runLoggedChatTurn(h.ctrl, 'and now?', {});
      assert.deepEqual(imagesOf(h.asked[1]).at(-1), ['SNAP1'], 'the host\'s own turn attaches its editor as before');
    } finally { h.off(); }
  }
});

test('a guest\'s turn is shown none of the host\'s earlier pictures; the host\'s next turn still replays the latest', async (t) => {
  const h = host();
  t.after(h.off);
  h.ctrl.addImageDataUrl('data:image/png;base64,SECRET', 'host.png');
  await runLoggedChatTurn(h.ctrl, 'look at mine', {});
  assert.deepEqual(imagesOf(h.asked[0]), [['SNAP1', 'SECRET']]);
  h.post();
  assert.ok(await until(() => h.freed() === 1));
  const seen = imagesOf(h.asked[1]);
  assert.deepEqual(seen.at(-1), ['SNAP2'], 'its own turn: the shared project\'s snapshot');
  assert.ok(seen.slice(0, -1).every((imgs) => imgs.length === 0), `no earlier picture: ${JSON.stringify(seen)}`);
  await runLoggedChatTurn(h.ctrl, 'again', {});
  assert.ok(imagesOf(h.asked[2]).slice(0, -1).flat().length > 0, 'the host\'s own turn keeps the replay rule');
});
