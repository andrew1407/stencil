// The shared chat's pictures on the host's side of the wire (contracts/pair §6c): the store's ids, its byte cap
// and what leaves with an entry or a stop; a posted picture reaching the chat hook decoded; the picture route;
// and a guest dropping an entry whose `images` break the rules.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { ChatImageStore } from '../../../js/net/pair/host/chatImages.js';
import { PairHost } from '../../../js/net/pair/host/guests.js';
import { PairHostStore } from '../../../js/net/pair/host/store.js';
import { respond } from '../../../js/net/pair/host/responder.js';
import { base64ToBytes, bytesToBase64, chatEntryOf, chatEventOf, chatImagesOf, pictureOk, pictureSize, signatureOk } from '../../../js/net/pair/chat.js';
import { readFileSync } from 'node:fs';
import { routeRequest } from '../../helpers/pairRig.js';

// Headers alone, each declaring a 1×1 picture (§6c reads the size, never decodes).
const PNG = Uint8Array.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, 0x49, 0x48, 0x44, 0x52, 0, 0, 0, 1, 0, 0, 0, 1, 8, 6, 0, 0, 0]);
const JPEG = Uint8Array.from([0xff, 0xd8, 0xff, 0xc0, 0, 17, 8, 0, 1, 0, 1, 3, 1, 0x11, 0]);
const WEBP = Uint8Array.from([0x52, 0x49, 0x46, 0x46, 22, 0, 0, 0, 0x57, 0x45, 0x42, 0x50, 0x56, 0x50, 0x38, 0x58, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]);
const ID = new RegExp(PAIR.chat.imageIdPattern);

test('each picture gets its own id in chat.imageIdPattern, and the store reads it back', () => {
  const store = new ChatImageStore();
  const ids = Array.from({ length: 50 }, () => store.add('image/png', PNG));
  for (const id of ids) assert.match(id, ID);
  assert.equal(new Set(ids).size, ids.length, 'random ids never repeat');
  assert.deepEqual(store.get(ids[0]), { type: 'image/png', bytes: PNG });
  assert.equal(store.get('abcd1234'), null);
});

test('past caps.maxChatImageStore the oldest go first; a picture over maxChatImageBytes or of another type is never held', () => {
  const store = new ChatImageStore({ caps: { maxChatImageStore: 50, maxChatImageBytes: 30 } });
  const a = store.add('image/png', PNG), b = store.add('image/jpeg', JPEG), c = store.add('image/webp', WEBP);
  assert.equal(store.get(a), null, 'the oldest left to make room');
  assert.ok(store.get(b) && store.get(c));
  assert.equal(store.bytes, JPEG.length + WEBP.length);
  const big = store.add('image/png', new Uint8Array(31));
  const gif = store.add('image/gif', PNG);
  assert.match(big, ID, 'one never held still has an id, its place shown gone');
  assert.equal(store.get(big), null);
  assert.equal(store.get(gif), null);
  store.keepFor([{ images: [{ id: c }] }]);
  assert.deepEqual([store.get(b), store.size], [null, 1], 'a picture no entry names leaves');
  store.clear();
  assert.deepEqual([store.size, store.bytes], [0, 0]);
});

test('PairHost: an entry carries its pictures; they leave with it past maxChatEntries, and all go when sharing stops or the host closes', () => {
  const host = new PairHost(new PairHostStore());
  const stray = host.chat.image('image/png', PNG);
  host.chat.share([]);
  assert.equal(host.chat.picture(stray), null, 'a picture no starting entry names is not kept');
  const first = host.chat.image('image/png', PNG);
  host.chat.entry({ id: 1, role: 'user', text: 'look', images: [{ id: first, type: 'image/png' }] });
  const kept = host.chat.image('image/jpeg', JPEG);
  host.chat.entry({ id: 2, role: 'assistant', text: 'made', images: [{ id: kept, type: 'image/jpeg' }] });
  for (let i = 3; i <= PAIR.caps.maxChatEntries + 1; i++) host.chat.entry({ id: i, role: 'user', text: `m${i}` });
  const hook = { image: (id) => host.chat.picture(id) };
  assert.equal(hook.image(first), null, 'the oldest entry left, its picture with it');
  assert.deepEqual(hook.image(kept), { type: 'image/jpeg', bytes: JPEG });
  host.chat.entry({ id: 2, role: 'assistant', text: 'redone', images: [] });
  assert.equal(hook.image(kept), null, 'a picture an entry no longer shows leaves');
  const again = host.chat.image('image/png', PNG);
  host.chat.share([{ id: 9, role: 'user', text: 'restart', images: [{ id: again, type: 'image/png' }] }]);
  assert.ok(hook.image(again), 'a restart keeps what its entries name');
  host.chat.share(null);
  assert.equal(hook.image(again), null, 'stopping drops them all');
  host.chat.share([]);
  assert.equal(hook.image(again), null, 'sharing again brings none of them back');
  const last = host.chat.image('image/png', PNG);
  host.chat.entry({ id: 1, role: 'user', text: 'x', images: [{ id: last, type: 'image/png' }] });
  host.close();
  assert.equal(hook.image(last), null, 'closing drops them all');
});

test('chatEntryOf carries at most maxChatImages pictures, and none that breaks the rules', () => {
  const ok = { id: 'abcd1234', type: 'image/png' };
  const many = Array.from({ length: PAIR.caps.maxChatImages + 2 }, () => ok);
  assert.equal(chatEntryOf({ id: 1, role: 'user', text: '', images: many }).images.length, PAIR.caps.maxChatImages);
  assert.deepEqual(chatEntryOf({ id: 1, role: 'user', text: '', images: [{ id: 'NO', type: 'image/png' }, { id: 'abcd1234', type: 'image/gif' }, ok] }).images, [ok]);
  assert.deepEqual(chatEntryOf({ id: 1, role: 'user', text: '' }).images, []);
});

test('a posted picture reaches the chat hook decoded; GET /pair/chat/images/{id} answers its bytes, nosniff, or 404', async () => {
  const store = new PairHostStore();
  const guest = { tokens: new Set(['t']), access: 'view' };
  const posted = [];
  const held = new Map([['abcd1234', { type: 'image/webp', bytes: WEBP }]]);
  const chat = { on: true, shared: () => chat.on, waiting: () => 0, post: (g, text, images) => posted.push({ text, images }), image: (id) => held.get(id) ?? null };
  const ask = (req) => respond(store, guest, routeRequest(req, 't'), chat);
  const res = await ask({ method: 'POST', path: '/pair/chat', json: { text: '', images: [{ type: 'image/png', data: bytesToBase64(PNG) }, { type: 'image/jpeg', data: bytesToBase64(JPEG) }] } });
  assert.equal(res.status, 202);
  assert.deepEqual(posted, [{ text: '', images: [{ type: 'image/png', bytes: PNG }, { type: 'image/jpeg', bytes: JPEG }] }]);
  const got = await ask({ method: 'GET', path: '/pair/chat/images/abcd1234' });
  assert.equal(got.status, 200);
  assert.equal(got.headers['content-type'], 'image/webp');
  assert.equal(got.headers['x-content-type-options'], 'nosniff');
  assert.deepEqual(got.body, WEBP);
  assert.equal((await ask({ method: 'GET', path: '/pair/chat/images/zzzz9999' })).status, 404);
  chat.on = false;
  assert.equal((await ask({ method: 'GET', path: '/pair/chat/images/abcd1234' })).status, 404, 'not shared: no picture');
  assert.equal((await ask({ method: 'POST', path: '/pair/chat', json: { text: 'x', images: [] } })).status, 409);
});

test('the picture rules: types, signatures, padded base64, the byte cap judged before decoding', () => {
  assert.ok(signatureOk('image/png', PNG) && signatureOk('image/jpeg', JPEG) && signatureOk('image/webp', WEBP));
  assert.ok(!signatureOk('image/png', JPEG) && !signatureOk('image/webp', PNG) && !signatureOk('image/gif', PNG));
  assert.deepEqual(base64ToBytes(bytesToBase64(PNG)), PNG);
  for (const bad of ['abc', 'a=bc', '***', ' AAAA', 7, null]) assert.equal(base64ToBytes(bad), null, String(bad));
  assert.equal(base64ToBytes(bytesToBase64(PNG), PNG.length - 1), null);
  // At the real cap the check runs over megabytes of base64.
  const big = Buffer.alloc(PAIR.caps.maxChatImageBytes, 7).toString('base64');
  assert.equal(base64ToBytes(big, PAIR.caps.maxChatImageBytes)?.length, PAIR.caps.maxChatImageBytes);
  assert.equal(base64ToBytes(`${big}AAAA`, PAIR.caps.maxChatImageBytes), null);
  assert.equal(base64ToBytes(`${big.slice(0, -4)}A=A=`), null);
  const caps = { maxChatImages: 1, maxChatImageBytes: 64 };
  assert.equal(chatImagesOf([{ type: 'image/png', data: bytesToBase64(PNG) }, { type: 'image/png', data: bytesToBase64(PNG) }], caps), null);
  assert.deepEqual(chatImagesOf(undefined, caps), []);
  for (const bad of [null, 'pic', {}, [null], [{ type: 'image/png' }], [{ data: bytesToBase64(PNG) }]]) assert.equal(chatImagesOf(bad, caps), null, JSON.stringify(bad));
});

test('a guest drops an entry whose images break §6c, and keeps one whose images are absent or valid', () => {
  const ok = { type: 'chatEntry', id: 3, role: 'user', text: 'x', by: 'Ann', pending: false };
  assert.deepEqual(chatEventOf(ok).entry.images, [], 'absent is none');
  const pic = { id: 'abcd1234', type: 'image/jpeg' };
  assert.deepEqual(chatEventOf({ ...ok, images: [{ ...pic, extra: 1 }] }).entry.images, [pic], 'only id and type are kept');
  const max = Array.from({ length: PAIR.caps.maxChatImages }, () => pic);
  assert.equal(chatEventOf({ ...ok, images: max }).entry.images.length, PAIR.caps.maxChatImages);
  for (const images of [null, 'x', {}, [...max, pic], [null], [{ id: 'abcd1234' }], [{ type: 'image/png' }],
    [{ id: 'ABCD1234', type: 'image/png' }], [{ id: 'abc', type: 'image/png' }], [{ id: 'a'.repeat(33), type: 'image/png' }],
    [{ id: 'abcd1234', type: 'image/gif' }], [{ id: 1234567890, type: 'image/png' }]]) {
    assert.equal(chatEventOf({ ...ok, images }), null, JSON.stringify(images));
  }
});

test('a picture\'s size is read from its header as the image-header corpus pins every sniffer', () => {
  const corpus = JSON.parse(readFileSync(new URL('../../../../common/fixtures/imageHeader/cases.json', import.meta.url), 'utf8'));
  const TYPES = { png: 'image/png', jpeg: 'image/jpeg', webp: 'image/webp' };
  for (const c of Array.isArray(corpus) ? corpus : corpus.cases) {
    const bytes = Uint8Array.from(atob(c.base64), (ch) => ch.charCodeAt(0));
    for (const [format, type] of Object.entries(TYPES)) {
      const want = c.expect?.format === format ? { w: c.expect.width, h: c.expect.height } : null;
      assert.deepEqual(pictureSize(type, bytes), want, `${c.name} as ${type}`);
    }
  }
  assert.ok(pictureOk('image/png', PNG) && pictureOk('image/jpeg', JPEG) && pictureOk('image/webp', WEBP));
});
