// The shared chat's pictures in the app (js/llm/chat/pairChat.js + pairPictures.js, contracts/pair §6c): the
// host's rows' pictures registered once and named by id, a guest's pictures its turn's attachments, nothing of
// the shared chat saved; a guest reading pictures as data: URLs in order, a gone one an empty place, and its
// staged pictures going with its message or refused here.
import { test, afterEach } from 'node:test';
import assert from 'node:assert/strict';
import { appendChatRow, chatLog, resetChatLog, runLoggedChatTurn, sharedChatController, forgetChatController,
  updateChatRow } from '../../../js/llm/chat/session.js';
import { wirePairChat } from '../../../js/llm/chat/pairChat.js';
import { GONE_PICTURE, UNREAD_PICTURE, dataUrlOf, guestPictures } from '../../../js/llm/chat/pairPictures.js';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { createChatPersistence } from '../../../js/llm/chat/persistence.js';
import { createChatController } from '../../../js/llm/chat/controller.js';
import { bytesToBase64 } from '../../../js/net/pair/chat.js';
import { makeStore } from '../../helpers/chatStoreRig.js';
import { fakePairCtl, keepPictures, pairChatApp, until as waitFor } from '../../helpers/pairChatRig.js';
import { mockClock, runOut } from '../../helpers/timers.js';

const until = async (ok) => assert.ok(await waitFor(ok), 'timed out');

const u32 = (n) => [(n >>> 24) & 255, (n >>> 16) & 255, (n >>> 8) & 255, n & 255];
// Headers that size the picture (§6c reads a picture's size before anything decodes it).
const PNG = Uint8Array.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, ...u32(13), 0x49, 0x48, 0x44, 0x52, ...u32(16), ...u32(12), 8, 6, 0, 0, 0]);
const JPEG = Uint8Array.from([0xff, 0xd8, 0xff, 0xc0, 0x00, 0x11, 0x08, 0x00, 0x0c, 0x00, 0x10, 0x03, 0x01]);
const PNG_URL = dataUrlOf('image/png', PNG);
const JPEG_URL = dataUrlOf('image/jpeg', JPEG);
const fakeCtl = fakePairCtl;
const rig = (state, controller = {}) => {
  const { app, ctrl, asked } = pairChatApp({ controller });
  const ctl = fakeCtl(state);
  const off = wirePairChat(app, ctl, { probe: async () => ({ ok: true }), prepare: keepPictures });
  return { app, ctl, ctrl, asked, off };
};
const toasts = [];
globalThis.document = { getElementById: (id) => (id === 'notify-balloon' ? { notify: (msg) => toasts.push(msg) } : null) };
afterEach(() => { toasts.length = 0; });

test('as host, a row\'s pictures are registered once and ride its entry by id; a stop forgets them', (t) => {
  const { ctl, off } = rig({ role: 'host', status: 'hosting', chatShare: false });
  t.after(off);
  const user = appendChatRow({ role: 'user', text: 'see', attachments: [{ name: 'a.png', kind: 'image', dataUrl: PNG_URL }] });
  ctl.set({ chatShare: true });
  assert.deepEqual(ctl.shared.at(-1)[0].images, [{ id: 'pic00001', type: 'image/png' }]);
  const answer = appendChatRow({ role: 'assistant', text: '…', pending: true });
  updateChatRow(answer.id, { pending: false, text: 'made', results: [{ label: 'sepia', dataUrl: JPEG_URL }] });
  assert.deepEqual(ctl.entries.at(-1).images, [{ id: 'pic00002', type: 'image/jpeg' }]);
  updateChatRow(user.id, { text: 'see', attachments: [...user.attachments] });
  updateChatRow(answer.id, {});
  assert.equal(ctl.registered.length, 2, 'an unchanged row is never registered again');
  assert.deepEqual(ctl.registered[1].bytes, JPEG);
  ctl.set({ chatShare: false });
  ctl.set({ chatShare: true });
  assert.equal(ctl.registered.length, 4, 'sharing again registers afresh: a stop dropped every picture');
});

test('as host, a guest\'s pictures are its turn\'s attachments and its row\'s, the host\'s staged ones stay staged', async (t) => {
  const staged = [{ name: 'mine.png', kind: 'image', use: 'analyze', dataUrl: JPEG_URL }];
  const { ctl, asked, off } = rig({ role: 'host', status: 'hosting', chatShare: true, peers: [{ id: 'g2', name: 'Ann', access: 'edit' }] }, { attachments: staged });
  t.after(off);
  ctl.set({});
  await new Promise((done) => ctl.emit('chatPost', { guest: { id: 'g2', name: 'Ann' }, text: '', images: [{ type: 'image/png', bytes: PNG }], done }));
  assert.equal(asked.length, 1);
  assert.equal(asked[0].attachments[0].dataUrl, PNG_URL);
  assert.equal(asked[0].attachments[0].thumb, PNG_URL, 'the row shows the thumbnail the pictures were prepared with');
  const row = chatLog().find((r) => r.role === 'user');
  assert.deepEqual([row.by, row.attachments.map((a) => a.dataUrl)], ['Ann', [PNG_URL]], 'the guest\'s row shows its picture');
  const entry = ctl.entries.find((e) => e.id === row.id);
  assert.match(entry.images[0].id, /^pic/);
  assert.deepEqual(ctl.registered[0].bytes, PNG, 'the host holds the bytes the guest sent');
  assert.deepEqual(staged.map((a) => a.name), ['mine.png']);
});

test('a peer turn shows the model the guest\'s pictures, never the host\'s staged ones, which stay', async () => {
  let seen = null;
  const controller = createChatController({
    stencil: { imageSize: null, lines: [], connections: [] }, loadImage: async () => {},
    getClient: () => ({ chat: async (msgs) => { seen = msgs; return JSON.stringify({ version: 1, reply: 'seen', actions: [] }); } }),
  });
  controller.addImageDataUrl(PNG_URL, 'host.png');
  await controller.send('what is it?', { refuseEdits: { peer: true, judge: () => ({ ops: [], note: 'n' }) }, attachments: [{ name: 'p', dataUrl: JPEG_URL, thumb: PNG_URL }] });
  const user = controller.history.find((m) => m.role === 'user');
  assert.deepEqual(user.images, [{ mediaType: 'image/jpeg', data: bytesToBase64(JPEG) }], 'the guest\'s picture, as prepared for the model');
  assert.ok(seen);
  assert.deepEqual(controller.attachments.map((a) => a.name), ['host.png']);
});

test('as host, nothing of the shared chat is saved — not while it shares, nor after it stops', async (t) => {
  resetChatLog();
  const store = makeStore();
  const app = { storage: { activeId: 'p1' }, activeProjectId: 'p1' };
  app.chatPersistence = createChatPersistence({ app, store, getSettings: () => ({ saveChats: true }) });
  forgetChatController(app);
  sharedChatController(app, { create: () => ({ busy: false, attachments: [], clearConversation() {}, seedHistory() {} }) });
  const ctl = fakeCtl({ role: 'host', status: 'hosting', chatShare: false });
  const off = wirePairChat(app, ctl, { probe: async () => ({ ok: true }) });
  t.after(off);
  appendChatRow({ role: 'user', text: 'mine, before' });
  await app.chatPersistence.flush();
  assert.equal(store.calls.save.length, 1);
  ctl.set({ chatShare: true });
  appendChatRow({ role: 'user', text: 'a guest\'s words', by: 'Ann' });
  appendChatRow({ role: 'assistant', text: 'answered' });
  await app.chatPersistence.flush();
  assert.equal(store.calls.save.length, 1, 'nothing while it shares');
  ctl.set({ chatShare: false });
  appendChatRow({ role: 'user', text: 'mine, after' });
  await app.chatPersistence.flush();
  const saved = store._map.get('p1').messages.map((m) => m.text);
  assert.deepEqual(saved, ['mine, before', 'mine, after'], 'what the shared chat added is never saved');
});

test('as guest, pictures are read as data: URLs in order, a gone one an empty place saying so; no object URL is made', async (t) => {
  const made = [];
  const realCreate = URL.createObjectURL;
  URL.createObjectURL = (b) => { made.push(b); return 'blob:x'; };
  mockClock(t);
  try {
    const { ctl, off } = rig({ role: 'guest', status: 'joined' });
    t.after(off);
    let release;
    const slow = new Promise((r) => { release = r; });
    ctl.chatPicture = async (id) => {
      if (id === 'slow0001') { await slow; return new Blob([PNG]); }
      if (id === 'jpeg0001') return new Blob([JPEG]);
      if (id === 'liar0001') return new Blob([JPEG]);
      throw Object.assign(new Error('not found'), { status: 404 });
    };
    ctl.emit('chat', { on: true });
    ctl.emit('chat', { entry: { id: 1, role: 'user', text: 'one', by: 'Ann', pending: false, images: [{ id: 'slow0001', type: 'image/png' }] } });
    ctl.emit('chat', { entry: { id: 2, role: 'assistant', text: 'two', by: '', pending: false } });
    ctl.emit('chat', { entry: { id: 3, role: 'assistant', text: 'three', by: '', pending: false,
      images: [{ id: 'jpeg0001', type: 'image/jpeg' }, { id: 'gone0001', type: 'image/png' }, { id: 'liar0001', type: 'image/png' }] } });
    await runOut(t);
    assert.deepEqual(chatLog(), [], 'an entry waits for the one before it, however long');
    t.mock.timers.reset();
    release();
    await until(() => chatLog().length === 3);
    assert.deepEqual(chatLog().map((r) => r.text), ['one', 'two', 'three']);
    assert.deepEqual(chatLog()[0].attachments, [{ name: 'picture 1', kind: 'image', dataUrl: PNG_URL }]);
    assert.deepEqual(chatLog()[2].results, [{ label: 'picture 1', dataUrl: JPEG_URL },
      { label: GONE_PICTURE, dataUrl: '', gone: true }, { label: UNREAD_PICTURE, dataUrl: '', gone: true }]);
    ctl.emit('chat', { on: false });
    assert.deepEqual(chatLog(), []);
    assert.equal(made.length, 0, 'object URLs stay at their baseline: none to revoke');
  } finally { URL.createObjectURL = realCreate; }
});

test('as guest, the staged pictures go with the message and leave once the host took them; a video or GIF is refused here', async (t) => {
  const { ctl, ctrl, off } = rig({ role: 'guest', status: 'joined' });
  t.after(off);
  ctl.emit('chat', { on: true });
  ctrl.attachments.push({ name: 'a.png', kind: 'image', use: 'analyze', dataUrl: PNG_URL });
  const res = await runLoggedChatTurn(ctrl, 'look', {});
  assert.equal(res.kind, 'shared');
  assert.deepEqual(ctl.posted, [{ text: 'look', images: [{ type: 'image/png', data: bytesToBase64(PNG) }] }]);
  assert.equal(ctrl.attachments.length, 0, 'cleared as an ordinary send clears them');
  for (const bad of [{ name: 'clip.mp4', kind: 'video', frames: [PNG_URL] }, { name: 'a.gif', kind: 'image', dataUrl: 'data:image/gif;base64,R0lGODlh' },
    { name: 'fake.png', kind: 'image', dataUrl: dataUrlOf('image/png', JPEG) }]) {
    ctrl.attachments.push(bad);
    const r = await runLoggedChatTurn(ctrl, 'again', {});
    assert.equal(r.ok, false);
    assert.match(toasts.at(-1), new RegExp(bad.name.replace('.', '\\.')));
    assert.deepEqual(ctrl.attachments, [bad], 'a refused picture stays staged');
    ctrl.attachments.length = 0;
  }
  assert.equal(ctl.posted.length, 1, 'nothing refused reached the host');
});

test('a guest reads a host\'s picture under caps.maxChatImageBytes: a larger one shows unread, never held', async () => {
  const big = new Uint8Array(PAIR.caps.maxChatImageBytes + 1);
  big.set(PNG);
  const pictures = guestPictures(async () => new Blob([big], { type: 'image/png' }));
  assert.deepEqual(await pictures.read({ id: 'big00001', type: 'image/png' }), { gone: UNREAD_PICTURE });
  const fits = guestPictures(async () => new Blob([PNG], { type: 'image/png' }));
  assert.ok((await fits.read({ id: 'ok000001', type: 'image/png' })).dataUrl);
});
