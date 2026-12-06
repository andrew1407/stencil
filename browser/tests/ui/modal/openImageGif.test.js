// A GIF in the Open-Image dialog (js/ui/openImage/mediaPairs.js, llm-chat.md §14.6): a deliberate change in this
// dialog alone — a GIF source is a video source, played on a GIF player made beside the tab's <video> on first
// use, which then is the clip the Frame row drives and the crop draws on; another source, the close and a
// reset let its decoder go.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement } from '../../helpers/dom.js';

const canvases = [];
globalThis.document = { createElement: (tag) => {
  const el = Object.assign(new EventTarget(), createStubElement(tag), { unloads: 0 });
  delete el.addEventListener;
  if (tag === 'canvas') canvases.push(el);
  return el;
} };
const { createMediaPairs } = await import('../../../js/ui/openImage/mediaPairs.js');
const { createGifPlayer } = await import('../../../js/ui/clip/gifPlayer.js');
const { isGifFile } = await import('../../../js/core/export/gifFrames.js');

const media = (tag) => createStubElement(tag, { cloneNode: () => media(tag), after() {}, pause() {} });
const rig = () => createMediaPairs({ previewImg: media('img'), previewVideo: media('video'), statusEl: createStubElement('div'),
  tab: () => 'file', onDecode() {}, onFrameBounds() {}, onSeeked() {} });

test('a GIF source plays on the tab\'s GIF player, made once, which the crop and Frame row then use', () => {
  const pairs = rig();
  const video = pairs.video();
  assert.equal(canvases.length, 0, 'no player until a GIF comes');
  Object.assign(pairs.st(), { isVideo: true, isGif: true });
  const gif = pairs.video();
  assert.notEqual(gif, video);
  assert.equal(typeof gif.loadBlob, 'function');
  assert.equal(pairs.clipFor('file'), gif);
  assert.equal(pairs.cropMedia(), gif);
  assert.equal(pairs.pairFor('file').gif, gif);
  assert.equal(canvases.length, 1);
  pairs.show(true);
  assert.deepEqual([gif.style.display, video.style.display], ['block', 'none']);
  pairs.st().isGif = false;
  assert.equal(pairs.video(), video, 'an MP4 next goes back to the <video>');
  pairs.show(true);
  assert.deepEqual([gif.style.display, video.style.display], ['none', 'block']);
});

for (const [what, end] of [['another source', (p) => p.stopClips('file')], ['the close', (p) => p.pauseAll()], ['a reset', (p) => p.resetAll()]]) {
  test(`${what} lets the GIF player's decoder go`, async () => {
    const pairs = rig();
    Object.assign(pairs.st(), { isVideo: true, isGif: true });
    const gif = pairs.video();
    let closed = 0;
    const opened = { width: 2, height: 2, frameCount: 1, timeline: { starts: [0], duration: 0.1 },
      frame: async () => ({ close() {} }), close: () => { closed += 1; } };
    createGifPlayer({ canvas: gif, open: async () => opened });
    gif.getContext = () => ({ drawImage() {} });
    await gif.loadBlob(new Blob(['GIF89a']));
    assert.equal(gif.readyState, 4);
    end(pairs);
    assert.deepEqual([closed, gif.readyState], [1, 0]);
  });
}

test('the dialog takes a GIF by type or name; a .gifv stays a video by extension', () => {
  assert.ok(isGifFile({ type: 'image/gif', name: 'a' }) && isGifFile({ name: 'cat.gif' }));
  assert.ok(!isGifFile({ type: 'video/mp4', name: 'cat.gifv' }));
});

test('the dialog\'s clip row: play/pause left of the scrub bar, hidden with it; play and pause reach the Frame row', async () => {
  const { openImageModalInner } = await import('../../../js/ui/openImage/markup.js');
  const html = openImageModalInner();
  const row = html.slice(html.indexOf('<div class="clip-scrub-row"'), html.indexOf('</div>', html.indexOf('<div class="clip-scrub-row"')));
  assert.ok(row.includes('style="display:none"'), 'hidden until a clip shows');
  assert.ok(row.indexOf('id="open-image-frame-play"') < row.indexOf('id="open-image-frame-scrub"'));
  assert.ok(/id="open-image-frame-play"[^>]*aria-label="Play"/.test(row) && row.includes('ic-play'));
  const states = [], seeks = [];
  const video = Object.assign(new EventTarget(), createStubElement('video'), { cloneNode: () => media('video'), after() {}, pause() {} });
  delete video.addEventListener;
  const pairs = createMediaPairs({ previewImg: media('img'), previewVideo: video, statusEl: createStubElement('div'),
    tab: () => 'file', onDecode() {}, onFrameBounds() {}, onSeeked: (el) => seeks.push(el), onPlayState: () => states.push(1) });
  pairs.st().isVideo = true;
  for (const t of ['play', 'timeupdate', 'pause']) video.dispatchEvent(new Event(t));
  assert.deepEqual([states.length, seeks.length], [2, 1]);
});
