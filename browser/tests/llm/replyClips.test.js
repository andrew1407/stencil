// A reply clip measured by playing it (js/llm/replyClips.js, llm-chat.md §14.6): the size comes
// from the first frame, and on every way out — played, refused, or never answering — the element
// is emptied, the object URL revoked and the timer gone.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../helpers/dom.js';
import { measureVideo, measureGif, measureReplyClip } from '../../js/llm/replyClips.js';
import { REPLY_IMAGES } from '../../js/llm/replyImages.js';

// One <video> stub per test, and the object URLs made and revoked.
const rig = (t) => {
  installDom();
  const urls = { made: [], revoked: [] };
  const videos = [];
  document.createElement = (tag) => {
    const v = createStubElement(tag, { videoWidth: 0, videoHeight: 0, loads: 0, load() { v.loads += 1; }, removeAttribute(k) { delete v[k]; } });
    videos.push(v);
    return v;
  };
  const real = { create: URL.createObjectURL, revoke: URL.revokeObjectURL };
  URL.createObjectURL = () => { urls.made.push(`blob:clip-${urls.made.length}`); return urls.made.at(-1); };
  URL.revokeObjectURL = (u) => urls.revoked.push(u);
  t.after(() => { URL.createObjectURL = real.create; URL.revokeObjectURL = real.revoke; });
  return { urls, videos };
};
const emptied = (v, urls) => {
  assert.equal('src' in v, false, 'the element holds no source');
  assert.equal(v.loads, 1, 'and was told to drop what it had read');
  assert.deepEqual(urls.revoked, urls.made, 'the object URL is revoked');
};

test('a clip that reaches its first frame gives its size, and is torn down', async (t) => {
  const { urls, videos } = rig(t);
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const size = measureVideo(new Blob(['x'], { type: 'video/mp4' }));
  const [v] = videos;
  assert.deepEqual([v.muted, v.preload, v.src], [true, 'auto', 'blob:clip-0']);
  Object.assign(v, { videoWidth: 640, videoHeight: 360 });
  v.dispatch('loadeddata', {});
  assert.deepEqual(await size, { width: 640, height: 360 });
  emptied(v, urls);
  t.mock.timers.tick(60_000);
  assert.equal(v.loads, 1, 'the timeout was cleared with it: no second teardown');
});

test('a clip the browser refuses rejects, and is torn down the same', async (t) => {
  const { urls, videos } = rig(t);
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const size = measureVideo(new Blob(['x'], { type: 'video/webm' }));
  videos[0].dispatch('error', {});
  await assert.rejects(size, /does not play here/);
  emptied(videos[0], urls);
});

test('a clip that never answers rejects at the timeout rather than hanging the reply', async (t) => {
  const { urls, videos } = rig(t);
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const size = measureVideo(new Blob(['x'], { type: 'video/mp4' }));
  let settled = false;
  size.catch(() => { settled = true; });
  t.mock.timers.tick(7_999);
  await Promise.resolve();
  assert.equal(settled, false, 'still inside its budget');
  t.mock.timers.tick(1);
  await assert.rejects(size, /does not play here/);
  emptied(videos[0], urls);
});

test('a GIF is measured through its decoder and closed, played or not; the kind picks the route', async (t) => {
  let closed = 0;
  const asked = [];
  const open = async (blob, _on, opts) => { asked.push(opts); return { width: 320, height: 200, close: () => { closed += 1; } }; };
  assert.deepEqual(await measureGif(new Blob(['x']), 512, open), { width: 320, height: 200 });
  assert.equal(closed, 1);
  assert.deepEqual([asked[0].tooLarge(512, 512), asked[0].tooLarge(513, 1), asked[0].tooLarge(1, 513)], [false, true, true]);
  await measureGif(new Blob(['x']), REPLY_IMAGES.maxSide, open);
  const side = REPLY_IMAGES.maxSide;
  assert.deepEqual([asked[1].tooLarge(side, REPLY_IMAGES.maxPixels / side), asked[1].tooLarge(side, side)], [false, true],
    'a screen within maxSide but past maxPixels is refused before any frame decodes');
  assert.ok(asked[0].budgetMs > 0, 'a GIF still being read has a budget too');
  await assert.rejects(measureGif(new Blob(['x']), 512, async () => { throw new Error('no decoder'); }), /no decoder/);

  const { videos } = rig(t);
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const size = measureReplyClip(new Blob(['x'], { type: 'video/mp4' }));
  assert.equal(videos.length, 1, 'anything but a GIF plays through a <video>');
  videos[0].dispatch('error', {});
  await assert.rejects(size);
});
