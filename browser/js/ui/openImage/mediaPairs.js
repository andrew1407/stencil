// One <img>/<video> pair per source tab of the Open-Image dialog, plus the events each pair
// answers. Part of ui/openImage/tabs.js, which decides which pair is on screen. A GIF source plays
// on a GIF player made beside the <video> on first use (ui/clip/gifPlayer.js, llm-chat.md §14.6).
import { retryWithoutCors } from '../canvas/mediaCors.js';
import { createGifPlayer } from '../clip/gifPlayer.js';

// What each pair holds: the source key being loaded, its kind, the object URL behind
// it, and a decode that landed while its tab was away (delivered on the way back).
const freshTab = () => ({ loading: null, isVideo: false, isGif: false, pending: false, objectUrl: null, src: '', pixelsReadable: true, download: null });

export function createMediaPairs({ previewImg, previewVideo, statusEl, tab, onDecode, onFrameBounds, onSeeked, onPlayState = () => {} }) {
  // One pair per tab (desktop twin: TabPreviewCache), so a switch back re-decodes nothing.
  let current = 'file';
  const media = { file: { img: previewImg, video: previewVideo, gif: null } };
  media.url = { img: previewImg.cloneNode(false), video: previewVideo.cloneNode(false), gif: null };
  for (const el of [media.url.img, media.url.video]) { el.removeAttribute('id'); el.style.display = 'none'; }
  previewImg.after(media.url.video, media.url.img);
  const tabState = { file: freshTab(), url: freshTab() };
  const st = () => tabState[tab()] || tabState.file;
  const gifFor = (name) => {
    const pair = media[name];
    if (pair.gif) return pair.gif;
    pair.gif = createGifPlayer();
    pair.gif.style.cssText = pair.video.style.cssText;
    pair.gif.style.display = 'none';
    pair.video.after(pair.gif);
    wireClip(name, pair.gif);
    return pair.gif;
  };
  // The tab's clip element: its GIF player for a GIF source, else its <video>.
  const clipFor = (name) => (tabState[name].isGif ? gifFor(name) : media[name].video);
  const img = () => media[current].img;
  const video = () => clipFor(current);

  // The crop rides whichever media is on show — for a video that is the PLAYER, so the
  // rect is drawn on the picture already there instead of on a second copy of it.
  const cropMedia = () => (st().isVideo ? video() : img());
  const mediaPixels = () => (st().isVideo
    ? { width: video().videoWidth, height: video().videoHeight }
    : { width: img().naturalWidth, height: img().naturalHeight });
  // A remote clip still downloading goes with what it would have been shown in.
  const revoke = (s) => {
    s.download?.abort();
    s.download = null;
    if (s.objectUrl) { URL.revokeObjectURL(s.objectUrl); s.objectUrl = null; }
  };

  // Each pair's own events. Only the ACTIVE tab's decode lands now; one arriving while
  // its tab is away waits (pending) and lands when the tab is shown again.
  const landed = (name, el) => { if (name === tab()) onDecode(el, mediaPixels()); else tabState[name].pending = true; };
  // A host that refuses the CORS ask fails the load — come back for the pixels-less one.
  const failed = (name, el) => {
    if (retryWithoutCors(el, tabState[name].src)) return;
    if (name === tab()) statusEl.textContent = 'Could not load that source.';
  };
  // A clip element answers only while it is its tab's clip.
  const wireClip = (name, el) => {
    const mine = () => tabState[name].isVideo && clipFor(name) === el;
    // An undecoded <video> reports 300x150, so the rect waits for its real frame size.
    el.addEventListener('loadeddata', () => {
      if (!mine()) return;
      if (name === tab()) onFrameBounds();
      landed(name, el);
    });
    el.addEventListener('error', () => { if (mine()) failed(name, el); });
    for (const type of ['seeked', 'timeupdate']) el.addEventListener(type, () => onSeeked(el));
    for (const type of ['play', 'pause']) el.addEventListener(type, () => { if (mine()) onPlayState(); });
  };
  const wireMedia = (name) => {
    const s = tabState[name], pair = media[name];
    pair.img.addEventListener('load', () => { if (!s.isVideo) landed(name, pair.img); });
    pair.img.addEventListener('error', () => { if (!s.isVideo) failed(name, pair.img); });
    wireClip(name, pair.video);
  };
  wireMedia('file');
  wireMedia('url');

  const swapTo = (name) => {
    for (const el of Object.values(media[current])) if (el) el.style.display = 'none';   // the outgoing pair
    current = name;
  };
  // The tab's clips let go of their source before it takes another.
  const stopClips = (name) => {
    media[name].video.pause();
    media[name].video.removeAttribute('src');
    media[name].gif?.unload();
  };
  // Only the media this source is shows, the other clip kind included.
  const show = (isVideo) => {
    const on = isVideo ? video() : img();
    for (const el of Object.values(media[current])) if (el) el.style.display = el === on ? 'block' : 'none';
  };
  // Full reset, so a prior open's image never leaks in.
  const resetAll = () => {
    for (const t of ['file', 'url']) {
      revoke(tabState[t]);
      Object.assign(tabState[t], freshTab());
      media[t].img.removeAttribute('src');
      media[t].img.style.opacity = media[t].video.style.opacity = '';
      if (media[t].gif) media[t].gif.style.opacity = '';
      stopClips(t);
    }
  };
  const pauseAll = () => {
    for (const t of ['file', 'url']) { revoke(tabState[t]); media[t].video.pause(); media[t].gif?.unload(); }
  };

  return { pairFor: (name) => media[name], clipFor, st, img, video,
           cropMedia, mediaPixels, revoke, swapTo, stopClips, show, resetAll, pauseAll };
}
