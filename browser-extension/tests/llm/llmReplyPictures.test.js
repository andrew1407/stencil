// src/llm/replyPictures.js — a reply picture's names (llm-chat.md §14.3), its live destinations and
// the two entries its bubble's menu gains (§14.2), and the dropped-picture warning line (§14).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import {
  copyDestination, downloadFileName, droppedPicturesText, freeProjectName, generatedDescription, generatedName,
  pictureDestinations, pictureFileName, pictureMenuEntries, uniqueGeneratedName, REPLY_PICTURE_MAX_SIDE,
} from '../../src/llm/replyPictures.js';
import { REPLY_IMAGES, replyImageOf } from '../../src/llm/replyImages.js';

test('names follow what the turn was about: a project, an image base name, or nothing', () => {
  assert.equal(generatedName('Kitchen plan'), 'Kitchen plan (generated)');
  assert.equal(generatedName('photo.final.jpg'), 'photo.final (generated)');
  assert.equal(generatedName(''), 'Generated image');
  assert.equal(generatedName(null), 'Generated image');
  assert.equal(generatedDescription('photo.png'), 'Generated from "photo"');
  assert.equal(generatedDescription(''), '');
});

test('a taken name gets the destination\'s " 2", " 3" suffix, compared case-insensitively', () => {
  assert.equal(uniqueGeneratedName('a.png', []), 'a (generated)');
  assert.equal(uniqueGeneratedName('a.png', ['A (Generated)']), 'a (generated) 2');
  assert.equal(uniqueGeneratedName('', ['Generated image', 'generated image 2']), 'Generated image 3');
  assert.equal(freeProjectName('x', (n) => n === 'x' || n === 'x 2'), 'x 3');
});

test('the handed-off file carries the name and the media type\'s extension', () => {
  assert.equal(pictureFileName('n (generated)', 'image/png'), 'n (generated).png');
  assert.equal(pictureFileName('n', 'image/jpeg'), 'n.jpg');
  assert.equal(pictureFileName('n', 'image/webp'), 'n.webp');
});

test('destinations: Locally first, then each saved server by its host; a dead entry is absent', () => {
  assert.deepEqual(pictureDestinations([]), [{ kind: 'local', label: 'Locally' }]);
  const two = pictureDestinations([{ url: 'https://a.test:8443', token: 't' }, null, { token: 'x' }, { url: 'http://b.test' }]);
  assert.deepEqual(two.map((d) => [d.kind, d.label]), [['local', 'Locally'], ['server', 'a.test:8443'], ['server', 'b.test']]);
  assert.equal(two[1].url, 'https://a.test:8443');
});

test('menu entries: the download first, then plain saves with no connection, destination submenus with one', () => {
  const plain = pictureMenuEntries(pictureDestinations([]));
  assert.deepEqual(plain.map((e) => [e.id, e.label]), [
    ['download', 'Download picture'], ['save', 'Save image as project'], ['saveOpen', 'Save image as project and open']]);
  assert.equal(plain[0].download, 'picture');
  const saves = plain.slice(1);
  assert.deepEqual(saves.map((e) => e.open), [false, true]);
  assert.ok(saves.every((e) => !e.children && e.destination.kind === 'local'));
  const sub = pictureMenuEntries(pictureDestinations([{ url: 'https://a.test' }])).slice(1);
  assert.ok(sub.every((e) => e.children.length === 2 && !e.destination));
  assert.deepEqual(sub[0].children.map((d) => d.label), ['Locally', 'a.test']);
});

test('a clip\'s menu leads with Download video, then Download current frame, then the same saves', () => {
  const clip = pictureMenuEntries(pictureDestinations([]), { clip: true });
  assert.deepEqual(clip.map((e) => [e.label, e.download || '']), [
    ['Download video', 'clip'], ['Download current frame', 'frame'], ['Save image as project', ''], ['Save image as project and open', '']]);
  assert.ok(clip.slice(0, 2).every((e) => !e.children && !e.destination));
});

test('a download is the §14.3 name with its type\'s extension, made safe for a file system', () => {
  assert.equal(downloadFileName('cat (generated)', 'image/png'), 'cat (generated).png');
  assert.equal(downloadFileName('cat (generated)', 'image/gif'), 'cat (generated).gif');
  assert.equal(downloadFileName('Generated image', 'video/mp4'), 'Generated image.mp4');
  assert.equal(downloadFileName('Generated image', 'video/webm'), 'Generated image.webm');
  assert.equal(downloadFileName('../a/b:c (generated)', 'image/jpeg'), '_a_b_c (generated).jpg');
  assert.equal(downloadFileName('..', 'image/png'), 'Generated image.png');
});

test('Save a copy goes to the origin\'s server home only while that server is saved', () => {
  const conns = [{ url: 'https://a.test' }];
  assert.equal(copyDestination({ name: 'x', serverUrl: 'https://a.test' }, conns).kind, 'server');
  assert.equal(copyDestination({ name: 'x', serverUrl: 'https://gone.test' }, conns).kind, 'local');
  assert.equal(copyDestination({ name: 'x' }, conns).kind, 'local');
  assert.equal(copyDestination(null, conns).kind, 'local');
});

test('the dropped warning spells its count per case, and nothing when none dropped', () => {
  assert.equal(droppedPicturesText(0), '');
  assert.equal(droppedPicturesText(undefined), '');
  assert.equal(droppedPicturesText(1), '1 picture from the model was dropped (unsupported or too large)');
  assert.equal(droppedPicturesText(3), '3 pictures from the model were dropped (unsupported or too large)');
});

test('the decode cap is the shared replyImages.maxSide', () => {
  assert.equal(REPLY_PICTURE_MAX_SIDE, REPLY_IMAGES.maxSide);
  assert.equal(REPLY_PICTURE_MAX_SIDE, 8192);
});

test('a provider reply buffers its text cap plus one clip as base64 (llm-providers.md §6.6)', async () => {
  const { MAX_REPLY_BYTES } = await import('../../src/llm/http.js');
  const PROVIDERS = (await import('../../src/config/providers.json', { with: { type: 'json' } })).default;
  assert.equal(MAX_REPLY_BYTES, PROVIDERS.reply.maxBytes + 4 * Math.ceil(REPLY_IMAGES.maxClipBytes / 3));
  assert.equal(MAX_REPLY_BYTES, 40 * 1024 * 1024);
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
  assert.equal(replyImageOf('image/png', still)?.data.length, still.length);
  assert.equal(replyImageOf('image/gif', clip)?.mediaType, 'image/gif');
  assert.equal(replyImageOf('image/png', payload(png, REPLY_IMAGES.maxBytes + 1)), null);
  assert.equal(replyImageOf('image/gif', payload(gif, REPLY_IMAGES.maxClipBytes + 1)), null);
  assert.equal(replyImageOf('image/png', `${still.slice(0, -4)}A=A=`), null, 'padding inside the last quad');
  assert.equal(replyImageOf('image/png', `${still}A`), null, 'not whole quads');
});
