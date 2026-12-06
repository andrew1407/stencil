// A reply clip's frame size (llm-chat.md §14.6), measured by playing it: a GIF through ImageDecoder
// (core/export/gifFrames.js), an MP4 or WebM through a <video> that must reach its first frame. A clip the
// browser cannot play rejects, and is dropped and counted like a picture that does not decode.
import { openGif } from '../core/export/gifFrames.js';

const CLIP_DECODE_TIMEOUT_MS = 8000;

export const measureGif = async (blob, open = openGif) => {
  const gif = await open(blob);
  try { return { width: gif.width, height: gif.height }; } finally { gif.close(); }
};

// The element is emptied and its object URL revoked on every way out.
export const measureVideo = (blob) => new Promise((resolve, reject) => {
  const v = document.createElement('video');
  const url = URL.createObjectURL(blob);
  let timer = 0;
  const finish = (size) => {
    clearTimeout(timer);
    v.removeAttribute('src');
    v.load();
    URL.revokeObjectURL(url);
    if (size) resolve(size); else reject(new Error('the clip does not play here'));
  };
  v.muted = true;
  v.preload = 'auto';
  v.addEventListener('loadeddata', () => finish({ width: v.videoWidth, height: v.videoHeight }), { once: true });
  v.addEventListener('error', () => finish(null), { once: true });
  timer = setTimeout(() => finish(null), CLIP_DECODE_TIMEOUT_MS);
  v.src = url;
});

export const measureReplyClip = (blob) => (blob.type === 'image/gif' ? measureGif(blob) : measureVideo(blob));
