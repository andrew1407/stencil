// A reply clip measured before it is drawn (llm-chat.md §14.6): its frame size and timeline, or
// null when this browser cannot play it — a video that never decodes a frame, a GIF with no
// WebCodecs ImageDecoder — so the bubble drops and counts it (§14.4). The bytes are the reply's own.
import { gifTimeline } from './clipTimeline.js';
import { pastReplyImageSize } from '../../../llm/replyImages.js';

export const bytesOf = (b64) => Uint8Array.from(atob(b64), (c) => c.charCodeAt(0));

const PROBE_TIMEOUT_MS = 8000;

// The first frame has to decode, not just the header. A recorder's WebM reports an endless duration
// until a seek past its end makes the browser read the real one.
const probeVideo = (clip, { doc, urlApi, timeoutMs }) => new Promise((resolve) => {
  const url = urlApi.createObjectURL(new Blob([bytesOf(clip.data)], { type: clip.mediaType }));
  const v = doc.createElement('video');
  let timer = 0;
  const done = (out) => {
    clearTimeout(timer);
    v.removeAttribute('src');
    v.load();
    urlApi.revokeObjectURL(url);
    resolve(out);
  };
  const measured = () => done({ width: v.videoWidth, height: v.videoHeight, seconds: Number.isFinite(v.duration) ? v.duration : 0 });
  v.addEventListener('loadeddata', () => {
    if (Number.isFinite(v.duration)) { measured(); return; }
    v.addEventListener('seeked', measured, { once: true });
    v.currentTime = 1e9;
  }, { once: true });
  v.addEventListener('error', () => done(null), { once: true });
  timer = setTimeout(() => done(null), timeoutMs);
  v.muted = true;
  v.preload = 'auto';
  v.src = url;
});

// A GIF's logical screen (bytes 6–9, little-endian) is the size every frame decodes to.
const gifScreen = (b) => ({ width: (b[6] | (b[7] << 8)) || 0, height: (b[8] | (b[9] << 8)) || 0 });

// Every frame is decoded once for its delay (µs on the frame) and closed at once. A screen past
// `maxSide` or maxPixels is refused before any decode, and a decode still running at the deadline is given up.
const probeGif = async (clip, { decoderApi, maxSide, timeoutMs, now }) => {
  if (typeof decoderApi !== 'function') return null;
  let dec = null;
  try {
    const data = bytesOf(clip.data);
    const screen = gifScreen(data);
    if (pastReplyImageSize(screen.width, screen.height, maxSide)) return null;
    const deadline = now() + timeoutMs;
    dec = new decoderApi({ data, type: clip.mediaType });
    await dec.tracks.ready;
    await dec.completed;
    const count = dec.tracks.selectedTrack ? dec.tracks.selectedTrack.frameCount : 0;
    const delays = [];
    let width = 0;
    let height = 0;
    for (let i = 0; i < count; i++) {
      if (now() > deadline) return null;
      const { image } = await dec.decode({ frameIndex: i });
      width = image.displayWidth;
      height = image.displayHeight;
      delays.push((Number(image.duration) || 0) / 1000);
      image.close();
    }
    return count ? { width, height, seconds: gifTimeline(delays).totalMs / 1000, delays } : null;
  } catch {
    return null;
  } finally {
    dec?.close();
  }
};

// `{ width, height, seconds, delays? }`, or null when the clip does not play here.
export const probeClip = (clip, {
  doc = globalThis.document,
  urlApi = globalThis.URL,
  decoderApi = globalThis.ImageDecoder,
  timeoutMs = PROBE_TIMEOUT_MS,
  maxSide = Infinity,
  now = () => performance.now(),
} = {}) => (clip.mediaType === 'image/gif'
  ? probeGif(clip, { decoderApi, maxSide, timeoutMs, now })
  : probeVideo(clip, { doc, urlApi, timeoutMs }));
