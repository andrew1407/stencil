// A clip's Frame row: the play/pause button, the scrub bar under the picture, the frame field and the settled
// seek they share. The Open-Image dialog's video source and a reply clip in the chat (llm-chat.md §14.6) both
// drive it; `video` is a <video> or a GIF player (gifPlayer.js), `media` the picture the button and bar span.
import { FRAME_INDEX_FPS } from '../../core/export/videoFrame.js';
import { icon } from '../icons.js';

// Desktop twin: OpenImageDialog's fetchTimer_ interval — one seek per settled drag.
const SEEK_SETTLE_MS = 80;

export function createFrameScrub({ frameEl, scrubEl, playEl = null, video, media, isVideoSource = () => true }) {
  // The field counts FRAMES (desktop's Frame row); every consumer below wants seconds.
  const frameSeconds = () => (Number(frameEl && frameEl.value) || 0) / FRAME_INDEX_FPS;
  const lastFrame = () => Math.max(0, Math.round((video().duration || 0) * FRAME_INDEX_FPS) - 1);
  // The button names what a press does; a clip stands paused until it is played.
  const syncPlay = () => {
    if (!playEl) return;
    const label = video().paused !== false ? 'Play' : 'Pause';
    playEl.innerHTML = icon(label === 'Play' ? 'play' : 'pause', { size: 14 });
    playEl.setAttribute('aria-label', label);
    playEl.dataset.title = label;
  };
  const syncFrameBounds = () => { frameEl.max = scrubEl.max = String(lastFrame()); syncPlay(); };
  // The bar shows how far in the frame sits; with the button, the two span exactly the picture above them.
  const syncScrub = () => {
    const n = Number(frameEl.value) || 0;
    scrubEl.value = String(n);
    const max = Number(scrubEl.max) || 0;
    scrubEl.style.setProperty('--scrub-fill', `${max > 0 ? (n / max) * 100 : 0}%`);
    const w = Math.round(media().getBoundingClientRect().width);
    if (w) (playEl ? scrubEl.parentNode : scrubEl).style.width = `${w}px`;
  };

  // ONE seek path for the field and the bar, so neither has to fake an event at the other.
  // Dragging fires per pixel, so the seek waits for the drag to settle (desktop: fetchTimer_).
  // Moving either pauses the clip on that frame (llm-chat §14.6).
  let seekTimer = 0;
  const seekToFrame = (n) => {
    frameEl.value = String(n);
    syncScrub();
    if (!isVideoSource() || !video().readyState) return;
    video().pause?.();
    syncPlay();
    clearTimeout(seekTimer);
    seekTimer = setTimeout(() => {
      seekTimer = 0;
      try { video().currentTime = n / FRAME_INDEX_FPS; } catch { /* out-of-range seek */ }
    }, SEEK_SETTLE_MS);
  };
  frameEl.addEventListener('input', () => seekToFrame(Number(frameEl.value) || 0));
  scrubEl.addEventListener('input', () => seekToFrame(Number(scrubEl.value) || 0));

  // Play runs muted and looping from the frame on screen, a seek still settling landed first.
  const toggle = () => {
    const v = video();
    if (!isVideoSource() || !v.readyState) return;
    if (v.paused === false) v.pause();
    else {
      if (seekTimer) { clearTimeout(seekTimer); seekTimer = 0; v.currentTime = (Number(frameEl.value) || 0) / FRAME_INDEX_FPS; }
      v.muted = true;
      v.loop = true;
      v.play()?.catch?.(() => {});
    }
    syncPlay();
  };
  playEl?.addEventListener('click', (e) => { e?.stopPropagation?.(); toggle(); });

  // A seek that has landed names the frame on screen — unless a newer one is already
  // on its way, in which case this would rewind the field the user just set.
  const showLandedFrame = (el) => {
    if (el !== video() || seekTimer) return;
    frameEl.value = String(Math.round(el.currentTime * FRAME_INDEX_FPS));
    syncScrub();
  };

  return { frameSeconds, syncFrameBounds, syncScrub, showLandedFrame, syncPlay, toggle };
}
