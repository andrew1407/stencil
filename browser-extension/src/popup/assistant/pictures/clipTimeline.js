// A reply clip's frame arithmetic (llm-chat.md §14.6): the Frame field counts at the Open Image
// dialog's fixed rate over the clip's timeline, a GIF's timeline being its frame delays added up.
// Pure; browser twin: browser/js/ui/clip/frameScrub.js and gifPlayer.js beside it.

// Browser FRAME_INDEX_FPS and the desktop's Frame row: a video's true rate is not readable.
export const CLIP_FPS = 30;

// Browsers play a GIF delay of 10 ms or less at 100 ms, so the timeline counts it that way too.
export const gifDelayMs = (ms) => (Number(ms) > 10 ? Number(ms) : 100);

const clampFrame = (n, last) => Math.min(Math.max(0, Math.round(Number(n) || 0)), Math.max(0, last));

// The last frame a `seconds`-long timeline holds; 0 for an empty or unknown one.
export const lastFrameOf = (seconds) => (Number.isFinite(seconds) && seconds > 0
  ? Math.max(0, Math.round(seconds * CLIP_FPS) - 1) : 0);
export const frameOfSeconds = (seconds, last) => clampFrame((Number(seconds) || 0) * CLIP_FPS, last);
export const secondsOfFrame = (frame) => Math.max(0, Number(frame) || 0) / CLIP_FPS;

// Each GIF frame's start in ms and the whole loop's length, from its raw delays.
export const gifTimeline = (delaysMs = []) => {
  const starts = [];
  let total = 0;
  for (const d of delaysMs) {
    starts.push(total);
    total += gifDelayMs(d);
  }
  return { starts, totalMs: total };
};

// The GIF frame on screen `ms` into the loop: the last whose start is not past it.
export const gifFrameAt = ({ starts, totalMs }, ms) => {
  if (!starts.length) return 0;
  const t = totalMs > 0 ? ((Number(ms) || 0) % totalMs + totalMs) % totalMs : 0;
  let lo = 0;
  let hi = starts.length - 1;
  while (lo < hi) {
    const mid = (lo + hi + 1) >> 1;
    if (starts[mid] <= t) lo = mid;
    else hi = mid - 1;
  }
  return lo;
};
