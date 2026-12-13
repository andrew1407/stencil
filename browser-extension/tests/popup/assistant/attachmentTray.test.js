// popup/assistant/attachments.js in the panel rig: a dropped video is sampled into the image slots
// the message still has, so it fills the tray without a refusal, and a full tray refuses it once,
// before anything is decoded.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../../helpers/popupRig.js';
import { stubEl } from '../../helpers/domStub.js';
import { MAX_ATTACHMENTS } from '../../../src/llm/chatController.js';
import { createAttachments } from '../../../src/popup/assistant/attachments.js';

// A <video> that answers a load and every seek at once, and a canvas that encodes one JPEG.
const videoRig = () => {
  const rig = installPopupRig();
  const seeks = [];
  const make = rig.doc.createElement;
  rig.doc.createElement = (tag) => {
    const el = make(tag);
    if (tag === 'canvas') Object.assign(el, { getContext: () => ({ drawImage() {} }), toDataURL: () => 'data:image/jpeg;base64,RlJBTUU=' });
    if (tag !== 'video') return el;
    Object.assign(el, { videoWidth: 64, videoHeight: 48, duration: 8 });
    let src = '';
    Object.defineProperty(el, 'src', { get: () => src, set(v) { src = v; queueMicrotask(() => el.fire('loadeddata')); } });
    Object.defineProperty(el, 'currentTime', { get: () => seeks.at(-1) ?? 0, set(v) { seeks.push(v); queueMicrotask(() => el.fire('seeked')); } });
    return el;
  };
  const urls = { createObjectURL: URL.createObjectURL, revokeObjectURL: URL.revokeObjectURL };
  URL.createObjectURL = () => 'blob:clip';
  URL.revokeObjectURL = () => {};
  const warns = [];
  const tray = createAttachments({ trayEl: stubEl('div'), transcriptEl: stubEl('div'), clearBtn: stubEl('button'),
    getItems: () => [], getPageUrl: () => '', addWarn: (w) => warns.push(w), attachImage: async () => ({}), isBusy: () => false });
  return { tray, warns, seeks, restore: () => { Object.assign(URL, urls); rig.restore(); } };
};
const CLIP = { name: 'clip.mp4', type: 'video/mp4' };
const STILL = { name: 'still.png', image: { mediaType: 'image/png', data: 'AA' } };

test('a dropped video fills the message\'s image slots with its frames and warns about nothing', async () => {
  const { tray, warns, seeks, restore } = videoRig();
  try {
    await tray.addPendingFile(CLIP);
    assert.deepEqual(tray.pending.map((p) => p.name), ['clip — frame 1', 'clip — frame 2', 'clip — frame 3']);
    assert.equal(tray.pending.length, MAX_ATTACHMENTS);
    assert.deepEqual(tray.pending[0].image, { mediaType: 'image/jpeg', data: 'RlJBTUU=' });
    assert.deepEqual(warns, []);
    assert.equal(seeks.length, MAX_ATTACHMENTS, 'only the frames that fit were decoded');
  } finally { restore(); }
});

test('a video beside a queued image takes the slots left; a full tray refuses it once and decodes nothing', async () => {
  const { tray, warns, seeks, restore } = videoRig();
  try {
    tray.addPending(STILL);
    await tray.addPendingFile(CLIP);
    assert.deepEqual(tray.pending.map((p) => p.name), ['still.png', 'clip — frame 1', 'clip — frame 2']);
    assert.deepEqual(warns, []);
    seeks.length = 0;
    await tray.addPendingFile(CLIP);
    assert.equal(tray.pending.length, MAX_ATTACHMENTS);
    assert.deepEqual(warns, [`Up to ${MAX_ATTACHMENTS} images per message — remove one first.`]);
    assert.deepEqual(seeks, []);
  } finally { restore(); }
});
