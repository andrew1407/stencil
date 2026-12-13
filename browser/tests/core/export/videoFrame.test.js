import { test } from 'node:test';
import assert from 'node:assert/strict';
import { isVideoFile, isVideoUrl, videoFrameDataUrl } from '../../../js/core/export/videoFrame.js';

// The predicates that decide whether to capture a frame, and the capture's teardown over a
// stub <video>: a failed or finished capture lets go of its media.

// Which extensions are video, case, ?query / #hash and MIME-over-name are pinned against the asset in
// tests/config/mediaTypes.test.js; here the inputs that list does not reach.
test('isVideoFile / isVideoUrl: no extension, an image MIME, an extension only in the path, padding and non-values', () => {
  assert.equal(isVideoFile({ type: 'video/webm', name: '' }), true);
  assert.equal(isVideoFile({ type: 'image/png', name: 'photo.png' }), false);
  assert.equal(isVideoFile({ type: '', name: 'no-ext' }), false);
  assert.equal(isVideoUrl('https://ex.example/no-ext'), false);
  assert.equal(isVideoUrl('https://ex.example/mp4-in-path/pic.png'), false);
  assert.equal(isVideoUrl('  https://ex.example/clip.m4v  '), true); // trimmed
  for (const v of [null, undefined]) assert.equal(isVideoFile(v), false);
  for (const v of [null, undefined, 42]) assert.equal(isVideoUrl(v), false);
});

test('a capture that ends, failed or timed out, empties the video and revokes its URL', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const videos = [];
  const revoked = [];
  const saved = { document: globalThis.document, revoke: URL.revokeObjectURL };
  globalThis.document = { createElement: () => {
    const v = { on: {}, src: '', loads: 0, addEventListener(type, fn) { this.on[type] = fn; },
      removeAttribute(name) { if (name === 'src') this.src = ''; }, load() { this.loads++; } };
    videos.push(v);
    return v;
  } };
  URL.revokeObjectURL = (u) => revoked.push(u);
  try {
    const failed = videoFrameDataUrl('blob:a', 0);
    videos[0].on.error();
    await assert.rejects(failed, /failed to load/);
    const stalled = videoFrameDataUrl('https://ex.example/clip.mp4', 0);
    t.mock.timers.tick(8000);
    await assert.rejects(stalled, /timeout/);
  } finally {
    globalThis.document = saved.document;
    URL.revokeObjectURL = saved.revoke;
  }
  for (const v of videos) {
    assert.equal(v.src, '', 'no source left to keep fetching');
    assert.equal(v.loads, 1, 'load() resets the element, freeing its decoder');
  }
  assert.deepEqual(revoked, ['blob:a', 'https://ex.example/clip.mp4']);
});
