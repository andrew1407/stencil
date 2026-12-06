// A GIF played as a video (llm-chat.md §14.6): a <canvas> answering the <video> calls the frame scrub and
// the Open-Image preview make — duration, currentTime, readyState, videoWidth/Height, paused, play, pause and
// the loadeddata / seeked / timeupdate / error events — over core/export/gifFrames.js. `unload` closes the
// decoder; a playing canvas that has left the page unloads itself at its next frame.
import { gifFrameAt, openGif } from '../../core/export/gifFrames.js';

const fire = (p, type) => p.canvas.dispatchEvent(new Event(type));
const stop = (p) => { if (p.timer) { p.clearTimer(p.timer); p.timer = 0; } };
const unload = (p) => {
  stop(p);
  p.gen += 1;
  p.paused = true;
  p.gif?.close();
  Object.assign(p, { gif: null, index: 0, time: 0 });
};

// Paints frame `i` in order behind any paint in flight; each frame is closed once drawn. False once the
// source has changed meanwhile.
const show = (p, i) => {
  const g = p.gen, source = p.gif;
  p.drawing = p.drawing.then(async () => {
    if (g !== p.gen || !source) return false;
    const frame = await source.frame(i);
    try { if (g === p.gen) p.canvas.getContext('2d').drawImage(frame, 0, 0); } finally { frame.close(); }
    return g === p.gen;
  }).catch(() => false);
  return p.drawing;
};

const schedule = (p) => {
  stop(p);
  if (p.paused || !p.gif || p.gif.timeline.starts.length < 2) return;
  const { starts, duration } = p.gif.timeline;
  const end = p.index + 1 < starts.length ? starts[p.index + 1] : duration;
  p.timer = p.setTimer(() => tick(p), Math.max(0, Math.round((end - p.time) * 1000)));
};
const tick = (p) => {
  p.timer = 0;
  if (p.seen && !p.canvas.isConnected) { unload(p); return; }
  p.seen ||= !!p.canvas.isConnected;
  const last = p.index + 1 >= p.gif.timeline.starts.length;
  if (last && !p.loop) { p.paused = true; fire(p, 'pause'); fire(p, 'ended'); return; }
  p.index = last ? 0 : p.index + 1;
  p.time = p.gif.timeline.starts[p.index];
  show(p, p.index).then((ok) => { if (ok) fire(p, 'timeupdate'); });
  schedule(p);
};

const play = (p) => {
  if (p.gif && p.paused) { p.paused = false; fire(p, 'play'); schedule(p); }
  return Promise.resolve();
};
const pause = (p) => {
  stop(p);
  if (!p.paused) { p.paused = true; fire(p, 'pause'); }
};
const seek = (p, t) => {
  if (!p.gif) return;
  p.time = Math.min(Math.max(0, Number(t) || 0), p.gif.timeline.duration);
  p.index = gifFrameAt(p.gif.timeline, p.time);
  show(p, p.index).then((ok) => { if (ok) { fire(p, 'seeked'); fire(p, 'timeupdate'); } });
  schedule(p);
};
const loadBlob = async (p, blob) => {
  unload(p);
  const g = p.gen;
  try {
    const opened = await p.open(blob);
    if (g !== p.gen) { opened.close(); return; }
    p.gif = opened;
    p.canvas.width = opened.width;
    p.canvas.height = opened.height;
    if (!(await show(p, 0))) return;
    fire(p, 'loadedmetadata');
    fire(p, 'loadeddata');
    if (p.autoplay) play(p);
  } catch {
    if (g === p.gen) fire(p, 'error');
  }
};

const prop = (get, set) => ({ get, set, configurable: true });
export const createGifPlayer = ({ canvas = document.createElement('canvas'), open = openGif,
  setTimer = (fn, ms) => setTimeout(fn, ms), clearTimer = (t) => clearTimeout(t) } = {}) => {
  const p = { canvas, open, setTimer, clearTimer, gif: null, index: 0, time: 0, paused: true, timer: 0, gen: 0,
    seen: false, loop: true, autoplay: false, drawing: Promise.resolve(true) };
  Object.defineProperties(canvas, {
    duration: prop(() => (p.gif ? p.gif.timeline.duration : NaN)),
    currentTime: prop(() => p.time, (t) => seek(p, t)),
    readyState: prop(() => (p.gif ? 4 : 0)),
    videoWidth: prop(() => p.gif?.width || 0),
    videoHeight: prop(() => p.gif?.height || 0),
    paused: prop(() => p.paused),
    loop: prop(() => p.loop, (v) => { p.loop = !!v; }),
    autoplay: prop(() => p.autoplay, (v) => { p.autoplay = !!v; }),
    play: { value: () => play(p), configurable: true },
    pause: { value: () => pause(p), configurable: true },
    loadBlob: { value: (blob) => loadBlob(p, blob), configurable: true },
    unload: { value: () => unload(p), configurable: true },
  });
  return canvas;
};
