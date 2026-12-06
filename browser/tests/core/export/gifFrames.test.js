// A GIF played as a video (js/core/export/gifFrames.js, llm-chat.md §14.6): its delays as the timeline, the
// frame at a time, the GIF tests, and openGif over a fake ImageDecoder — every frame it decodes is closed,
// and the decoder too when the GIF does not open; no ImageDecoder throws, so the caller drops it.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { gifFrameAt, gifTimeline, isGifFile, isGifUrl, openGif } from '../../../js/core/export/gifFrames.js';

// A fake ImageDecoder over `delaysMs`, counting what it hands out and what is closed.
export const fakeDecoder = (delaysMs, { width = 8, height = 6, failAt = -1 } = {}) => {
  const tally = { frames: 0, framesClosed: 0, decoders: 0, decodersClosed: 0 };
  class Decoder {
    constructor({ type }) { assert.equal(type, 'image/gif'); tally.decoders += 1; }
    tracks = { ready: Promise.resolve(), selectedTrack: { frameCount: delaysMs.length } };
    completed = Promise.resolve();
    async decode({ frameIndex }) {
      if (frameIndex === failAt) throw new Error('corrupt frame');
      tally.frames += 1;
      return { image: { displayWidth: width, displayHeight: height, duration: delaysMs[frameIndex] * 1000,
        index: frameIndex, close() { tally.framesClosed += 1; } } };
    }
    close() { tally.decodersClosed += 1; }
  }
  return { Decoder, tally };
};

test('the timeline is the delays added up; a delay of 10 ms or less plays as 100 ms', () => {
  assert.deepEqual(gifTimeline([50, 0, 200]), { starts: [0, 0.05, 0.15], duration: 0.35 });
  assert.deepEqual(gifTimeline([10, 11]), { starts: [0, 0.1], duration: 0.111 });
  assert.deepEqual(gifTimeline([]), { starts: [], duration: 0 });
});

test('the frame on screen at a time, clamped to the timeline', () => {
  const t = gifTimeline([100, 100, 100]);
  assert.deepEqual([0, 0.099, 0.1, 0.25, 0.3, 9, -1].map((s) => gifFrameAt(t, s)), [0, 0, 1, 2, 2, 2, 0]);
  assert.equal(gifFrameAt(gifTimeline([]), 1), 0);
});

test('a GIF by type or name, a link by its path, never a .gifv', () => {
  assert.ok(isGifFile({ type: 'image/gif', name: 'x' }));
  assert.ok(isGifFile({ type: '', name: 'A.GIF' }));
  assert.ok(!isGifFile({ type: 'image/png', name: 'a.png' }) && !isGifFile(null));
  assert.ok(isGifUrl('https://a.example/x.gif?w=2') && isGifUrl('https://a.example/x.gif#f'));
  assert.ok(!isGifUrl('https://a.example/x.gifv') && !isGifUrl('https://a.example/gif'));
});

test('openGif reads every delay, closes every frame it decoded, and hands frames out on demand', async () => {
  const { Decoder, tally } = fakeDecoder([40, 60]);
  const gif = await openGif(new Blob(['GIF89a']), Decoder);
  assert.deepEqual([gif.width, gif.height, gif.frameCount, gif.timeline.duration], [8, 6, 2, 0.1]);
  assert.equal(tally.framesClosed, tally.frames);
  const f = await gif.frame(1);
  assert.equal(f.index, 1);
  f.close();
  gif.close();
  assert.deepEqual([tally.frames, tally.framesClosed, tally.decodersClosed], [3, 3, 1]);
});

test('a GIF that does not open closes its decoder; no ImageDecoder throws', async () => {
  const { Decoder, tally } = fakeDecoder([40, 60, 80], { failAt: 2 });
  await assert.rejects(openGif(new Blob(['GIF89a']), Decoder), /corrupt/);
  assert.deepEqual([tally.framesClosed, tally.frames, tally.decodersClosed], [2, 2, 1]);
  await assert.rejects(openGif(new Blob(['GIF89a']), undefined), /ImageDecoder/);
});
