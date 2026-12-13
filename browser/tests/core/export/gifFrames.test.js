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

// A GIF header naming a `width` × `height` logical screen.
const gifOf = (width, height) => new Blob([Uint8Array.of(0x47, 0x49, 0x46, 0x38, 0x39, 0x61, width & 255, width >> 8, height & 255, height >> 8)]);

test('a GIF whose screen is past the cap is refused off its header, before a decoder exists', async () => {
  const { Decoder, tally } = fakeDecoder([40, 60]);
  await assert.rejects(openGif(gifOf(16385, 4), Decoder), /too large/, 'the editor\'s decoded-pixel cap by default');
  await assert.rejects(openGif(gifOf(16384, 16385), Decoder), /too large/);
  await assert.rejects(openGif(gifOf(300, 200), Decoder, { tooLarge: (w, h) => w > 256 || h > 256 }), /too large/);
  assert.deepEqual([tally.decoders, tally.frames], [0, 0], 'nothing was decoded for any of them');
  (await openGif(gifOf(256, 256), Decoder, { tooLarge: (w, h) => w > 256 || h > 256 })).close();
  assert.deepEqual([tally.decoders, tally.frames, tally.decodersClosed], [1, 2, 1], 'a screen at the cap opens');
});

test('a frame walk past its budget is given up: the decoder and every frame it decoded are closed', async () => {
  const { Decoder, tally } = fakeDecoder([40, 60, 80, 100]);
  let clock = 0;
  const now = () => { clock += 30; return clock; };   // the deadline is read once, then once a frame
  await assert.rejects(openGif(gifOf(8, 6), Decoder, { budgetMs: 70, now }), /too long/);
  assert.deepEqual([tally.frames, tally.framesClosed, tally.decodersClosed], [2, 2, 1]);
});

test('a reply GIF is measured under replyImages.maxSide and the clip timeout, never decoded past either', async () => {
  const { measureGif } = await import('../../../js/llm/replyClips.js');
  const { REPLY_IMAGES } = await import('../../../js/llm/replyImages.js');
  const { Decoder, tally } = fakeDecoder([40, 60], { width: 320, height: 240 });
  const seen = [];
  const open = (blob, _decoder, limits) => { seen.push(limits.budgetMs); return openGif(blob, Decoder, limits); };
  await assert.rejects(measureGif(gifOf(REPLY_IMAGES.maxSide + 1, 10), undefined, open), /too large/);
  await assert.rejects(measureGif(gifOf(10, 400), 399, open), /too large/);
  assert.deepEqual([tally.decoders, tally.frames], [0, 0]);
  assert.deepEqual(await measureGif(gifOf(320, 240), undefined, open), { width: 320, height: 240 });
  assert.deepEqual([tally.decodersClosed, seen], [1, [8000, 8000, 8000]]);
});
