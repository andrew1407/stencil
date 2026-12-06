// A reply clip in its bubble (llm-chat.md §14.6), paused on frame 0: a play/pause button left of a
// scrub bar, and a Frame field, kept in step both ways; moving either pauses on that frame.
// Browser twin: browser/js/ui/chat/row/replyClip.js over ui/clip/frameScrub.js.
import { icon } from '../../../lib/icons.js';
import { setTip } from '../../../lib/tip/tip.js';
import { frameOfSeconds, lastFrameOf, secondsOfFrame } from './clipTimeline.js';

// The controls' DOM: the panel's .icon-btn, a native range the skins tint, and its .num field.
const controls = (doc, last) => {
  const play = doc.createElement('button');
  play.type = 'button';
  play.className = 'icon-btn chat-clip-play';
  const bar = doc.createElement('div');
  bar.className = 'chat-clip-bar';
  const scrub = doc.createElement('input');
  scrub.type = 'range';
  scrub.className = 'chat-clip-scrub';
  scrub.min = '0';
  scrub.max = String(last);
  scrub.step = '1';
  scrub.value = '0';
  scrub.setAttribute('aria-label', 'Clip frame');
  const row = doc.createElement('div');
  row.className = 'chat-clip-frame';
  const label = doc.createElement('label');
  label.textContent = 'Frame';
  const field = doc.createElement('input');
  field.type = 'number';
  field.className = 'num';
  field.min = '0';
  field.max = String(last);
  field.step = '1';
  field.value = '0';
  field.setAttribute('aria-label', 'Clip frame');
  setTip(label, 'The clip’s frame, counted at 30 per second; its buttons and menu act on this frame');
  row.append(label, field);
  bar.append(play, scrub);
  return { play, scrub, field, bar, row };
};

// The button names what it will do: Play while paused, Pause while playing.
const showPlayState = (btn, paused) => {
  if (!btn) return;
  btn.innerHTML = icon(paused ? 'play' : 'pause', { size: 14 });   // fixed glyph, never user data
  btn.setAttribute('aria-label', paused ? 'Play' : 'Pause');
  btn.dataset.state = paused ? 'paused' : 'playing';
};

// `media` is clipMedia's shape; `raf`/`caf` drive the follow loop while it plays.
export const createClipSync = ({ media, scrub, field, play = null, raf = globalThis.requestAnimationFrame, caf = globalThis.cancelAnimationFrame }) => {
  const last = lastFrameOf(media.seconds);
  let loop = 0;
  const show = (n) => {
    const v = String(n);
    if (field.value !== v) field.value = v;
    if (scrub.value !== v) scrub.value = v;
  };
  const follow = () => {
    loop = 0;
    if (media.paused) return;
    show(frameOfSeconds(media.time, last));
    loop = raf(follow);
  };
  // play/pause, from the media or from us: the loop runs only while it plays.
  const onState = () => {
    if (loop) caf(loop);
    loop = 0;
    showPlayState(play, media.paused);
    if (media.paused) show(frameOfSeconds(media.time, last));
    else loop = raf(follow);
  };
  const seekTo = (raw) => {
    const n = frameOfSeconds(secondsOfFrame(raw), last);
    media.pause();
    media.seek(secondsOfFrame(n));
    show(n);
  };
  const onField = () => seekTo(field.value);
  const onScrub = () => seekTo(scrub.value);
  const onPlay = (e) => { e?.stopPropagation?.(); if (media.paused) media.play(); else media.pause(); };
  field.addEventListener('input', onField);
  scrub.addEventListener('input', onScrub);
  play?.addEventListener('click', onPlay);
  return {
    last,
    onState,
    frameNow: () => Number(field.value) || 0,
    dispose: () => {
      if (loop) caf(loop);
      loop = 0;
      field.removeEventListener('input', onField);
      scrub.removeEventListener('input', onScrub);
      play?.removeEventListener('click', onPlay);
    },
  };
};

// The frame on screen as a still PNG picture of the clip's size.
const stillOf = async (media, clip, doc) => {
  const source = await media.frame();
  try {
    const canvas = doc.createElement('canvas');
    canvas.width = clip.width;
    canvas.height = clip.height;
    canvas.getContext('2d').drawImage(source, 0, 0, clip.width, clip.height);
    const dataUrl = canvas.toDataURL('image/png');
    return { mediaType: 'image/png', data: dataUrl.slice(dataUrl.indexOf(',') + 1), dataUrl, width: clip.width, height: clip.height };
  } finally {
    if (source !== media.el) source.close?.();
  }
};

// `makeMedia(clip, { onState })` is clipMedia; the figure gets the media and its two controls.
export const mountClip = (fig, clip, { makeMedia, doc = globalThis.document, raf, caf }) => {
  let sync = null;
  const media = makeMedia(clip, { doc, onState: () => sync?.onState() });
  const { play, scrub, field, bar, row } = controls(doc, lastFrameOf(media.seconds));
  sync = createClipSync({ media, scrub, field, play, raf, caf });
  const toggle = () => (media.paused ? media.play() : media.pause());
  media.el.addEventListener('click', toggle);
  fig.append(media.el, bar, row);
  sync.onState();
  return {
    still: () => stillOf(media, clip, doc),
    dispose: () => {
      media.el.removeEventListener('click', toggle);
      sync.dispose();
      media.dispose();
    },
  };
};
