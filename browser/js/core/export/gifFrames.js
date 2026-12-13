// A GIF played as a video (llm-chat.md §14.6): its frame delays added up are its timeline, and its frames
// come from the WebCodecs ImageDecoder. Used by the chat's reply clips and the open-image modal's GIF source;
// no DOM — the still is drawn on an OffscreenCanvas. Pure but for openGif and gifFrameFile.
import { imageTooLarge, IMAGE_TOO_LARGE } from '../image/decodeLimit.js';

// Browsers play a delay of 10 ms or less (most often 0) as 100 ms; the raw zeros would give no timeline.
const SHORT_DELAY_MS = 10;
const DEFAULT_DELAY_MS = 100;

export const isGifFile = (file) => !!file && (file.type === 'image/gif' || /\.gif$/i.test(file.name || ''));
export const isGifUrl = (url) => typeof url === 'string' && /\.gif(\?|#|$)/i.test(url.trim());

// Each frame's start and the whole length, in seconds.
export const gifTimeline = (delaysMs = []) => {
  const starts = [];
  let total = 0;
  for (const d of delaysMs) {
    starts.push(total / 1000);
    total += Number(d) > SHORT_DELAY_MS ? Number(d) : DEFAULT_DELAY_MS;
  }
  return { starts, duration: total / 1000 };
};

// The frame on screen at `seconds`, clamped to the timeline.
export const gifFrameAt = ({ starts = [], duration = 0 } = {}, seconds = 0) => {
  const t = Math.min(Math.max(0, Number(seconds) || 0), duration);
  let lo = 0, hi = Math.max(0, starts.length - 1);
  while (lo < hi) {
    const mid = (lo + hi + 1) >> 1;
    if (starts[mid] <= t) lo = mid; else hi = mid - 1;
  }
  return lo;
};

// A GIF's logical screen (header bytes 6–9, little-endian), the size every frame is composited to; zeros
// for bytes that are no GIF.
export const gifScreen = (data) => {
  const b = new Uint8Array(data, 0, Math.min(10, data.byteLength));
  const signed = b.length === 10 && b[0] === 0x47 && b[1] === 0x49 && b[2] === 0x46 && b[3] === 0x38;
  return signed ? { width: b[6] | (b[7] << 8), height: b[8] | (b[9] << 8) } : { width: 0, height: 0 };
};

// Every frame is decoded once for its delay and closed; `frame(i)` hands one out that the caller closes.
// A screen `tooLarge` refuses is thrown out before a decoder exists, and a walk still decoding `budgetMs`
// after it began is given up.
export const openGif = async (blob, Decoder = globalThis.ImageDecoder,
  { tooLarge = imageTooLarge, budgetMs = Infinity, now = () => globalThis.performance.now() } = {}) => {
  if (typeof Decoder !== 'function') throw new Error('this browser cannot play a GIF (no ImageDecoder)');
  const data = await blob.arrayBuffer(), screen = gifScreen(data);
  if (tooLarge(screen.width, screen.height)) throw new Error(IMAGE_TOO_LARGE);
  const deadline = now() + budgetMs;
  const decoder = new Decoder({ data, type: 'image/gif' });
  try {
    await decoder.tracks.ready;
    await decoder.completed;
    const count = decoder.tracks.selectedTrack?.frameCount || 0;
    if (!count) throw new Error('the GIF has no frames');
    const delays = [];
    let width = 0, height = 0;
    for (let i = 0; i < count; i++) {
      if (now() > deadline) throw new Error('the GIF takes too long to read');
      const { image } = await decoder.decode({ frameIndex: i });
      try {
        if (!i) { width = image.displayWidth; height = image.displayHeight; }
        delays.push((Number(image.duration) || 0) / 1000);
      } finally { image.close(); }
    }
    return {
      width, height, frameCount: count, timeline: gifTimeline(delays),
      frame: async (i) => (await decoder.decode({ frameIndex: i })).image,
      close: () => decoder.close(),
    };
  } catch (err) {
    decoder.close();
    throw err;
  }
};

// The frame at `seconds` as a PNG File named after the GIF (the open-image modal's capture).
export const gifFrameFile = async (file, seconds = 0, Decoder = globalThis.ImageDecoder) => {
  const gif = await openGif(file, Decoder);
  try {
    const frame = await gif.frame(gifFrameAt(gif.timeline, seconds));
    try {
      const canvas = new OffscreenCanvas(gif.width, gif.height);
      canvas.getContext('2d').drawImage(frame, 0, 0);
      const png = await canvas.convertToBlob({ type: 'image/png' });
      return new File([png], `${(file.name || 'frame').replace(/\.[^.]+$/, '')}.png`, { type: 'image/png' });
    } finally { frame.close(); }
  } finally { gif.close(); }
};
