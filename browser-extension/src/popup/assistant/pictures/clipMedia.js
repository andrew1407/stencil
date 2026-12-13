// A reply clip's player (llm-chat.md §14.6): a muted looping <video> for MP4/WebM, a GIF played
// as a video through WebCodecs' ImageDecoder onto a canvas, both paused on frame 0 until played.
// One shape — time in seconds, seek, play/pause, the frame on screen — given back on dispose.
import { bytesOf } from './clipProbe.js';
import { gifFrameAt, gifTimeline } from './clipTimeline.js';

const mediaNode = (doc, tag, clip) => {
  const el = doc.createElement(tag);
  el.className = 'chat-picture-img chat-clip-media';
  el.width = clip.width;
  el.height = clip.height;
  return el;
};

// `onState()` hears every play and pause, the browser's own included.
export const videoMedia = (clip, { doc = globalThis.document, urlApi = globalThis.URL, onState = () => {} } = {}) => {
  const url = urlApi.createObjectURL(new Blob([bytesOf(clip.data)], { type: clip.mediaType }));
  const v = mediaNode(doc, 'video', clip);
  v.muted = true;
  v.loop = true;
  v.playsInline = true;
  v.preload = 'auto';
  v.setAttribute('aria-label', 'Video from the assistant');
  v.addEventListener('play', onState);
  v.addEventListener('pause', onState);
  v.src = url;
  return {
    el: v,
    seconds: clip.seconds,
    get paused() { return v.paused; },
    get time() { return v.currentTime || 0; },
    play: () => { v.play()?.catch?.(() => {}); },
    pause: () => v.pause(),
    seek: (s) => { try { v.currentTime = s; } catch { /* out-of-range seek */ } },
    frame: async () => v,
    dispose: () => {
      v.removeEventListener('play', onState);
      v.removeEventListener('pause', onState);
      v.pause();
      v.removeAttribute('src');
      v.load();
      urlApi.revokeObjectURL(url);
    },
  };
};

// Playback runs on the wall clock, so `time` moves smoothly between frame changes.
export const gifMedia = (clip, {
  doc = globalThis.document, decoderApi = globalThis.ImageDecoder, now = () => performance.now(), onState = () => {},
} = {}) => {
  const canvas = mediaNode(doc, 'canvas', clip);
  canvas.setAttribute('role', 'img');
  canvas.setAttribute('aria-label', 'Animation from the assistant');
  const ctx = canvas.getContext('2d');
  const timeline = gifTimeline(clip.delays || []);
  const loopMs = timeline.totalMs || 1;
  const dec = new decoderApi({ data: bytesOf(clip.data), type: clip.mediaType });
  let at = 0;
  let base = 0;
  let playing = false;
  let timer = 0;
  let shown = -1;
  let wanted = 0;
  let closed = false;

  const msNow = () => (playing ? (now() - base) % loopMs : at);
  // A decode that lands after a newer one was asked for is closed undrawn.
  const draw = (i) => {
    if (i === shown || closed) return;
    shown = i;
    const ticket = ++wanted;
    dec.decode({ frameIndex: i }).then(({ image }) => {
      if (!closed && ticket === wanted) ctx.drawImage(image, 0, 0, canvas.width, canvas.height);
      image.close();
    }).catch(() => {});
  };
  const tick = () => {
    const t = msNow();
    const i = gifFrameAt(timeline, t);
    if (!doc.hidden) draw(i);   // a hidden panel keeps the clock and decodes nothing
    const next = (i + 1 < timeline.starts.length ? timeline.starts[i + 1] : loopMs) - t;
    timer = setTimeout(tick, Math.max(10, next));
  };
  const play = () => {
    if (playing || closed) return;
    base = now() - at;
    playing = true;
    tick();
    onState();
  };
  const pause = () => {
    if (!playing) return;
    at = msNow();
    playing = false;
    clearTimeout(timer);
    onState();
  };
  const seek = (s) => {
    at = ((Number(s) || 0) * 1000) % loopMs;
    if (playing) base = now() - at;
    draw(gifFrameAt(timeline, at));
  };
  const frame = async () => (await dec.decode({ frameIndex: gifFrameAt(timeline, msNow()) })).image;
  draw(0);
  return {
    el: canvas,
    seconds: clip.seconds,
    get paused() { return !playing; },
    get time() { return msNow() / 1000; },
    play, pause, seek, frame,
    dispose: () => {
      pause();
      closed = true;
      dec.close();
    },
  };
};

export const clipMedia = (clip, deps) => (clip.mediaType === 'image/gif' ? gifMedia(clip, deps) : videoMedia(clip, deps));
