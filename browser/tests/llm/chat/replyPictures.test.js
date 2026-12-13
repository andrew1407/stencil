// A reply's pictures through the chat (llm-chat.md §14): the decode-time drop and its one warning line,
// the §14.3 names and §14.2 destinations, the controller carrying them, and the never-rules — no picture
// reaches the replayed history, the saved chat or a paired guest.
import { test } from 'node:test';
import assert from 'node:assert';
import { makeController, makeClient } from '../../helpers/chatControllerRig.js';
import { droppedPicturesNote, freeGeneratedName, generatedDescription, generatedName, homeDestination,
  measureReplyPicture, pictureDestinations, savedPictureNotice, settleReplyPictures } from '../../../js/llm/generatedPictures.js';
import { REPLY_IMAGES, replyImageOf } from '../../../js/llm/replyImages.js';
import { replyWithWarnings, settledReplyText } from '../../../js/llm/chat/reply.js';
import { buildChatDoc, rowsToMessages } from '../../../js/llm/chat/store.js';
import { hostPictures } from '../../../js/llm/chat/pairPictures.js';

const PNG = { mediaType: 'image/png', data: 'iVBORw0KGgo=' };
const sized = (w, h) => async () => ({ width: w, height: h });

test('the dropped line: none for zero, one line per case however many', () => {
  assert.strictEqual(droppedPicturesNote(0), '');
  assert.strictEqual(droppedPicturesNote(1), '1 picture from the model was dropped (unsupported or too large)');
  assert.strictEqual(droppedPicturesNote(3), '3 pictures from the model were dropped (unsupported or too large)');
});

test('settle: a picture past maxSide or maxPixels, or one that does not decode, is counted, never shown', async () => {
  const side = REPLY_IMAGES.maxSide;
  const short = REPLY_IMAGES.maxPixels / side;
  const kept = await settleReplyPictures([PNG], sized(640, 480));
  assert.deepStrictEqual(kept, { pictures: [{ dataUrl: `data:image/png;base64,${PNG.data}`, mediaType: 'image/png',
    width: 640, height: 480 }], dropped: 0 });
  assert.deepStrictEqual(await settleReplyPictures([PNG], sized(side, short)), { ...kept, pictures: [{ ...kept.pictures[0], width: side, height: short }] });
  assert.strictEqual((await settleReplyPictures([PNG], sized(side, short + 1))).dropped, 1);
  assert.strictEqual((await settleReplyPictures([PNG], sized(side, side))).dropped, 1);
  assert.strictEqual((await settleReplyPictures([PNG], sized(side + 1, 10))).dropped, 1);
  assert.strictEqual((await settleReplyPictures([PNG], sized(10, side + 1))).dropped, 1);
  assert.strictEqual((await settleReplyPictures([PNG], async () => { throw new Error('bad'); })).dropped, 1);
  assert.strictEqual((await settleReplyPictures([PNG], sized(0, 0))).dropped, 1);
});

test('§14.3 names: the project, else the image, else Generated image; made free case-blind', () => {
  assert.strictEqual(generatedName({ project: 'Cat' }), 'Cat (generated)');
  assert.strictEqual(generatedName({ base: 'photo' }), 'photo (generated)');
  assert.strictEqual(generatedName({}), 'Generated image');
  assert.strictEqual(generatedDescription({ project: 'Cat' }), 'Generated from "Cat"');
  assert.strictEqual(generatedDescription({}), '');
  assert.strictEqual(freeGeneratedName('Cat (generated)', ['cat (GENERATED)']), 'Cat (generated) 2');
  assert.strictEqual(freeGeneratedName('Generated image', ['Other']), 'Generated image');
});

test('§14.2 destinations: Locally, the live servers, then the host; Save a copy goes home', () => {
  const dests = pictureDestinations({ servers: ['https://a.example/'], host: { address: 'https://h.pair.invalid', name: 'Mac' } });
  assert.deepStrictEqual(dests.map((d) => [d.kind, d.label]), [['local', 'Locally'], ['server', 'a.example'], ['host', 'Mac']]);
  assert.deepStrictEqual(pictureDestinations().map((d) => d.kind), ['local']);
  assert.strictEqual(homeDestination(dests, 'https://a.example/').kind, 'server');
  assert.strictEqual(homeDestination(dests, 'https://gone.example').kind, 'local');
  assert.strictEqual(savedPictureNotice('X', dests[0]), 'Saved “X” locally');
  assert.strictEqual(savedPictureNotice('X', dests[2], true), 'Saved and opened “X” on the host Mac');
});

test('§14.6 a clip is kept by its frame size; one this browser cannot play is dropped and counted', async () => {
  const MP4 = { mediaType: 'video/mp4', data: 'AAAAGGZ0eXBpc29t' };
  const kept = await settleReplyPictures([MP4], sized(320, 240));
  assert.deepStrictEqual(kept, { pictures: [{ dataUrl: `data:video/mp4;base64,${MP4.data}`, mediaType: 'video/mp4',
    width: 320, height: 240 }], dropped: 0 });
  assert.strictEqual((await settleReplyPictures([MP4], sized(REPLY_IMAGES.maxSide + 1, 10))).dropped, 1);
  // Node has no ImageDecoder: the default measure cannot play a GIF, so it is dropped, never an error.
  const GIF = { mediaType: 'image/gif', data: 'R0lGODlhAQABAAAAACw=' };
  assert.deepStrictEqual(await settleReplyPictures([GIF]), { pictures: [], dropped: 1 });
});

const pictureClient = (reply, images, dropped = 0) => {
  const client = makeClient(reply);
  client.chatReply = async (turn) => ({ text: await client.chat(turn), images, dropped });
  return client;
};

test('the controller carries the decoded pictures; the wire and decode drops add one line', async () => {
  const client = pictureClient('Here it is.', [PNG, PNG, { ...PNG, data: 'BIG' }], 1);
  const { controller } = makeController(client, {
    measurePicture: async (img) => (img.data === 'BIG' ? { width: 9000, height: 10 } : { width: 4, height: 3 }) });
  const entry = await controller.send('draw me a cat');
  assert.strictEqual(entry.pictures.length, 2);
  assert.deepStrictEqual(entry.pictures.map((p) => [p.width, p.height]), [[4, 3], [4, 3]]);
  assert.strictEqual(entry.pictureNote, droppedPicturesNote(2));
  assert.ok(!entry.warnings.includes(entry.pictureNote));
  // §14.4: the replayed history holds the reply's text and no picture of its own.
  const assistant = controller.history.filter((m) => m.role === 'assistant');
  assert.ok(assistant.length && assistant.every((m) => !m.images), 'no assistant turn carries images');
});

test('a reply of pictures alone is no blank one; a text-only client still answers', async () => {
  assert.strictEqual(settledReplyText({ reply: '', warnings: [], pictures: [{}] }), '');
  assert.notStrictEqual(settledReplyText({ reply: '', warnings: [] }), '');
  const { controller } = makeController(makeClient('Plain.'));
  const entry = await controller.send('hi');
  assert.deepStrictEqual(entry.pictures, []);
});

// A picture and each clip kind (§14.6) alike: the clip is never persisted nor relayed either.
const NEVER_KINDS = [['a picture', 'image/png'], ['a GIF clip', 'image/gif'], ['an MP4 clip', 'video/mp4'], ['a WebM clip', 'video/webm']];

for (const [kind, mediaType] of NEVER_KINDS) {
  test(`§14.4 never persisted: a reply with ${kind} saves as its text alone`, () => {
    const pictures = [{ dataUrl: `data:${mediaType};base64,AAAA`, mediaType, width: 1, height: 1 }];
    const msgs = rowsToMessages([{ id: 1, role: 'user', text: 'draw' }, { id: 2, role: 'assistant', text: 'Done.', pictures }]);
    assert.deepStrictEqual(msgs, [{ role: 'user', text: 'draw' }, { role: 'assistant', text: 'Done.' }]);
    assert.ok(!JSON.stringify(buildChatDoc(msgs, 1)).includes('AAAA'));
  });

  test(`§14.4 never relayed: a paired host sends a reply with ${kind} with nothing of it`, () => {
    const sent = [];
    const pics = hostPictures((type, bytes) => { sent.push(type); return `id${sent.length}`; });
    const pictures = [{ dataUrl: `data:${mediaType};base64,iVBORw0KGgo=`, mediaType, width: 1, height: 1 }];
    assert.deepStrictEqual(pics.of({ id: 2, role: 'assistant', text: 'Done.', pictures }), []);
    assert.deepStrictEqual(sent, []);
  });
}

test('the dropped-pictures line stands on its own, outside the bracketed plan warnings', () => {
  const note = droppedPicturesNote(1);
  assert.strictEqual(replyWithWarnings({ reply: 'Here.', warnings: [], pictureNote: note }), `Here.\n⚠ ${note}`);
  assert.strictEqual(replyWithWarnings({ reply: 'Here.', warnings: ['skipped x'], pictureNote: note }),
    `Here.\n(skipped x)\n⚠ ${note}`);
});

// A model's picture is measured before `maxSide` can refuse it: off an <img>, which decodes nothing, never a bitmap.
test('a still is measured without a full decode, and its object URL is given back either way', async (t) => {
  const saved = { Image: globalThis.Image, createImageBitmap: globalThis.createImageBitmap, make: URL.createObjectURL, revoke: URL.revokeObjectURL };
  const urls = new Set();
  let decodes = 0, fail = false;
  globalThis.createImageBitmap = async () => { decodes += 1; return { width: 1, height: 1 }; };
  globalThis.Image = class {
    naturalWidth = 30000; naturalHeight = 20000;
    set src(_) { queueMicrotask(() => (fail ? this.onerror() : this.onload())); }
  };
  URL.createObjectURL = () => { const u = `blob:${urls.size}`; urls.add(u); return u; };
  URL.revokeObjectURL = (u) => urls.delete(u);
  t.after(() => { Object.assign(globalThis, { Image: saved.Image, createImageBitmap: saved.createImageBitmap }); URL.createObjectURL = saved.make; URL.revokeObjectURL = saved.revoke; });
  assert.deepStrictEqual(await measureReplyPicture(PNG), { width: 30000, height: 20000 });
  fail = true;
  await assert.rejects(measureReplyPicture(PNG), /does not decode/);
  assert.deepStrictEqual([decodes, urls.size], [0, 0]);
});

// The base64 check runs over the whole payload: it must hold at the caps, megabytes in.
const payload = (signature, bytes) => {
  const buf = Buffer.alloc(bytes);
  buf.set(signature);
  return buf.toString('base64');
};

test('a picture and a clip are judged at their caps, megabytes of base64 in, and dropped one byte past', () => {
  const png = [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a], gif = [0x47, 0x49, 0x46, 0x38, 0x39, 0x61];
  const still = payload(png, REPLY_IMAGES.maxBytes), clip = payload(gif, REPLY_IMAGES.maxClipBytes);
  assert.strictEqual(replyImageOf('image/png', still)?.data.length, still.length);
  assert.strictEqual(replyImageOf('image/gif', clip)?.mediaType, 'image/gif');
  assert.strictEqual(replyImageOf('image/png', payload(png, REPLY_IMAGES.maxBytes + 1)), null);
  assert.strictEqual(replyImageOf('image/gif', payload(gif, REPLY_IMAGES.maxClipBytes + 1)), null);
  assert.strictEqual(replyImageOf('image/png', `${still.slice(0, -4)}A=A=`), null, 'padding inside the last quad');
  assert.strictEqual(replyImageOf('image/png', `${still}A`), null, 'not whole quads');
});
