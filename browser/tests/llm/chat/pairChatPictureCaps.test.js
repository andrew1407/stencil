// The shared chat's picture caps in the app (js/llm/chat/pairPictures.js, contracts/pair §6c D4): a picture whose
// header declares more than caps.maxChatImageSide / maxChatImagePixels, or no readable size, is never decoded or
// shown; one that does not decode is dropped, never sent as posted; and what a guest holds of the host's stays
// within caps.maxChatImageStore, the oldest shown gone.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { chatLog } from '../../../js/llm/chat/session.js';
import { wirePairChat } from '../../../js/llm/chat/pairChat.js';
import { GONE_PICTURE, UNREAD_PICTURE, dataUrlOf, guestPictures, outgoingPictures, peerAttachments } from '../../../js/llm/chat/pairPictures.js';
import { fakePairCtl, pairChatApp, until } from '../../helpers/pairChatRig.js';

const u32 = (n) => [(n >>> 24) & 255, (n >>> 16) & 255, (n >>> 8) & 255, n & 255];
const png = (w, h, pad = 0) => Uint8Array.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, ...u32(13), 0x49, 0x48, 0x44, 0x52,
  ...u32(w), ...u32(h), 8, 6, 0, 0, 0, ...new Array(pad).fill(0)]);
const SIDE = PAIR.caps.maxChatImageSide;
const BOMBS = {
  'a 20000 px square': png(20000, 20000),
  'a side past the cap': png(SIDE + 1, 1),
  'more pixels than the cap': png(SIDE, Math.ceil(PAIR.caps.maxChatImagePixels / SIDE) + 1),
  'no size in its header': Uint8Array.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 1, 2, 3]),
};
const decoder = () => {
  const decoded = [];
  return { decoded, downscale: async (blob) => { decoded.push(blob.size); return 'data:image/png;base64,AAAA'; }, thumb: async () => 'data:image/jpeg;base64,BBBB' };
};

test('a guest\'s picture past the side or pixel cap, or of no readable size, is never decoded; one that fits is, once', async () => {
  for (const [what, bytes] of Object.entries(BOMBS)) {
    const d = decoder();
    assert.deepEqual(await peerAttachments([{ type: 'image/png', bytes }], d.downscale, d.thumb), [], what);
    assert.deepEqual(d.decoded, [], `${what}: nothing decoded`);
  }
  const d = decoder();
  const fits = await peerAttachments([{ type: 'image/png', bytes: png(SIDE, 10) }], d.downscale, d.thumb);
  assert.deepEqual(fits, [{ name: 'picture 1', dataUrl: 'data:image/png;base64,AAAA', thumb: 'data:image/jpeg;base64,BBBB' }]);
  assert.equal(d.decoded.length, 1);
});

test('a guest\'s picture that does not decode is dropped, never handed to the model as posted', async () => {
  const failing = async () => { throw new Error('decode failed'); };
  assert.deepEqual(await peerAttachments([{ type: 'image/png', bytes: png(64, 64) }], failing, async (u) => u), []);
  assert.deepEqual(await peerAttachments([{ type: 'image/png', bytes: png(64, 64) }], async () => 'not a data url'), []);
});

test('as host, a guest\'s bomb reaches neither its row nor the model; the message is still answered', async (t) => {
  const { app, asked } = pairChatApp();
  const ctl = fakePairCtl({ role: 'host', status: 'hosting', chatShare: true, peers: [{ id: 'g2', name: 'Ann', access: 'edit' }] });
  const d = decoder();
  const off = wirePairChat(app, ctl, { probe: async () => ({ ok: true }), prepare: (images) => peerAttachments(images, d.downscale, d.thumb) });
  t.after(off);
  ctl.set({});
  await new Promise((done) => ctl.emit('chatPost', { guest: { id: 'g2', name: 'Ann' }, text: 'look', images: [{ type: 'image/png', bytes: BOMBS['a 20000 px square'] }], done }));
  assert.deepEqual(asked.map((a) => [a.text, a.attachments.length]), [['look', 0]]);
  assert.deepEqual(chatLog().find((r) => r.role === 'user').attachments, []);
  assert.deepEqual(d.decoded, []);
});

test('as guest, a host\'s picture past the caps reads as unreadable, never as a data: URL', async () => {
  for (const bytes of Object.values(BOMBS)) {
    const pictures = guestPictures(async () => new Blob([bytes], { type: 'image/png' }));
    assert.deepEqual(await pictures.read({ id: 'bomb0001', type: 'image/png' }), { gone: UNREAD_PICTURE });
    assert.equal(pictures.bytes, 0, 'nothing held');
  }
});

test('as guest, a staged picture the host would refuse for its size is refused here, saying why', () => {
  const out = outgoingPictures([{ name: 'huge.png', kind: 'image', dataUrl: dataUrlOf('image/png', BOMBS['a 20000 px square']) }]);
  assert.match(out.error, new RegExp(`^huge\\.png is over ${SIDE} px a side or \\d+ megapixels`));
  assert.ok(outgoingPictures([{ name: 'ok.png', kind: 'image', dataUrl: dataUrlOf('image/png', png(SIDE, SIDE / 2)) }]).images);
});

test('a guest holds at most its budget of the host\'s pictures: the oldest go, each said, and read again as gone', async () => {
  const one = png(8, 8, 1000);
  const dropped = [];
  const pictures = guestPictures(async () => new Blob([one], { type: 'image/png' }), { budget: one.length * 2 + 10, dropped: (id) => dropped.push(id) });
  for (const id of ['pic00001', 'pic00002', 'pic00003']) assert.ok((await pictures.read({ id, type: 'image/png' })).dataUrl);
  assert.deepEqual(dropped, ['pic00001']);
  assert.equal(pictures.bytes, one.length * 2, 'within the budget');
  assert.deepEqual(await pictures.read({ id: 'pic00001', type: 'image/png' }), { gone: GONE_PICTURE }, 'not fetched again');
  pictures.forget(['pic00002']);
  assert.equal(pictures.bytes, one.length, 'a forgotten picture gives its bytes back');
  pictures.clear();
  assert.equal(pictures.bytes, 0);
});

test('as guest, a picture dropped for the budget shows as an empty place in the row that showed it', async (t) => {
  const one = png(8, 8, 1000);
  const { app } = pairChatApp();
  const ctl = fakePairCtl({ role: 'guest', status: 'joined' });
  ctl.chatPicture = async () => new Blob([one], { type: 'image/png' });
  const off = wirePairChat(app, ctl, { probe: async () => ({ ok: true }), budget: one.length * 2 + 10 });
  t.after(off);
  ctl.emit('chat', { on: true });
  ctl.emit('chat', { entry: { id: 1, role: 'user', text: 'a', by: 'Ann', pending: false, images: [{ id: 'pic00001', type: 'image/png' }, { id: 'pic00002', type: 'image/png' }] } });
  ctl.emit('chat', { entry: { id: 2, role: 'assistant', text: 'b', by: '', pending: false, images: [{ id: 'pic00003', type: 'image/png' }] } });
  assert.ok(await until(() => chatLog().length === 2));
  const [user, answer] = chatLog();
  assert.deepEqual(user.attachments.map((a) => !!a.gone), [true, false], 'the oldest left');
  assert.equal(user.attachments[0].name, GONE_PICTURE);
  assert.equal(answer.results[0].dataUrl, dataUrlOf('image/png', one));
});
