// A reply clip in its bubble (llm-chat.md §14.6): paused on its first frame where a picture would stand — a
// <video> for MP4 and WebM, ui/clip/gifPlayer.js for a GIF — with the Open-Image dialog's play/pause, scrub bar
// and Frame field under it. `still()` is the current frame as a PNG of the clip's size; `release()` frees it.
import { createFrameScrub } from '../../clip/frameScrub.js';
import { createGifPlayer } from '../../clip/gifPlayer.js';
import { blobOfDataUrl } from '../../../core/project/store/thumbBlobs.js';

// The player and how it lets go: a GIF closes its decoder, a video empties itself and revokes its URL.
const clipPlayer = (pic) => {
  const blob = blobOfDataUrl(pic.dataUrl);
  if (pic.mediaType === 'image/gif') {
    const gif = createGifPlayer();
    gif.loadBlob(blob);
    return { el: gif, release: () => gif.unload() };
  }
  const v = document.createElement('video');
  const url = URL.createObjectURL(blob);
  Object.assign(v, { muted: true, loop: true, playsInline: true, preload: 'auto' });
  v.src = url;
  let released = false;
  const release = () => {
    if (released) return;
    released = true;
    v.pause();
    v.removeAttribute('src');
    v.load();
    URL.revokeObjectURL(url);
  };
  // A playing media element leaving the page is paused by the browser: that pause lets it go.
  v.addEventListener('pause', () => { if (!v.isConnected) release(); });
  return { el: v, release };
};

// The play/pause button left of the bar, the two spanning the clip (openImage.css .clip-scrub-row).
const scrubRow = () => {
  const bar = document.createElement('div');
  bar.className = 'clip-scrub-row';
  const play = document.createElement('button');
  Object.assign(play, { type: 'button', className: 'btn-icon clip-play' });
  const scrub = document.createElement('input');
  Object.assign(scrub, { type: 'range', className: 'oi-scrub', min: '0', max: '0', step: '1', value: '0' });
  scrub.setAttribute('aria-label', 'Clip frame');
  bar.append(play, scrub);
  return { bar, scrub, play };
};

const frameRow = () => {
  const row = document.createElement('div');
  row.className = 'chat-reply-clip-frame';
  const label = document.createElement('label');
  label.textContent = 'Frame';
  const field = document.createElement('input');
  Object.assign(field, { type: 'number', min: '0', step: '1', value: '0' });
  field.setAttribute('aria-label', 'Clip frame');
  label.appendChild(field);
  row.appendChild(label);
  return { row, field };
};

export const replyClip = (pic, i) => {
  const { el, release } = clipPlayer(pic);
  el.className = 'chat-reply-picture-img chat-reply-clip-media';
  el.width = pic.width;
  el.height = pic.height;
  el.setAttribute('aria-label', `Clip ${i + 1} from the assistant`);
  const { bar, scrub, play } = scrubRow();
  const { row, field } = frameRow();
  const frame = createFrameScrub({ frameEl: field, scrubEl: scrub, playEl: play, video: () => el, media: () => el });
  frame.syncPlay();
  el.addEventListener('loadeddata', () => { frame.syncFrameBounds(); frame.syncScrub(); });
  for (const type of ['timeupdate', 'seeked']) el.addEventListener(type, () => frame.showLandedFrame(el));
  for (const type of ['play', 'pause']) el.addEventListener(type, () => frame.syncPlay());
  el.addEventListener('click', (e) => { e?.stopPropagation?.(); frame.toggle(); });
  const still = () => {
    const c = document.createElement('canvas');
    c.width = el.videoWidth || pic.width;
    c.height = el.videoHeight || pic.height;
    c.getContext('2d').drawImage(el, 0, 0, c.width, c.height);
    return { dataUrl: c.toDataURL('image/png'), mediaType: 'image/png', width: c.width, height: c.height };
  };
  return { nodes: [el, bar, row], still, release, frame };
};
