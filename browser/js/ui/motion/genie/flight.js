// The genie flight: a window's picture (genie/shot.js) warped between its box and its icon
// (genie/warp.js) on a canvas laid over the page, one frame per display refresh. Desktop twin:
// support/genie/GenieGhost.hpp.
import { genieFlowSide, genieSink, genieWarp } from './warp.js';

// The tuned lengths (ms) at the default speed: the open is the unhurried half.
export const GENIE_OPEN_MS = 560;
export const GENIE_CLOSE_MS = 480;
export const GENIE_CANVAS_CLASS = 'genie-flight';
// Each band overlaps its neighbours by this much (CSS px), so no seam shows at a fractional scale.
const SEAM_PX = 0.25;

// Gentle at both ends: each band already eases on its own (warp.js genieTravel).
const easeInOutSine = (t) => -(Math.cos(Math.PI * t) - 1) / 2;
const easeOutSine = (t) => Math.sin((t * Math.PI) / 2);
// Room past the flight's own span (CSS px), so the seam overlap is never clipped.
const BOUNDS_PAD_PX = 4;
// A flight's length (ms): `ms`, at least one; with no usable `ms`, the tuned length of its direction.
const flightMs = (ms, opening) => (Number.isFinite(ms) ? Math.max(1, ms) : opening ? GENIE_OPEN_MS : GENIE_CLOSE_MS);

// Paints the warp at progress `p` onto `ctx` (CSS px; the context carries the device scale).
const clear = (ctx) => {
  ctx.save();
  ctx.setTransform(1, 0, 0, 1, 0, 0);
  ctx.clearRect(0, 0, ctx.canvas.width, ctx.canvas.height);
  ctx.restore();
};
export function paintGenie(ctx, shot, win, icon, side, p) {
  clear(ctx);
  const sw = shot.width, sh = shot.height;
  for (const { target: t, source: s } of genieWarp(win, icon, side, p)) {
    if (!(t.width > 0 && t.height > 0)) continue;
    ctx.drawImage(shot, s.x * sw, s.y * sh, s.w * sw, s.h * sh,
      t.left - SEAM_PX, t.top - SEAM_PX, t.width + 2 * SEAM_PX, t.height + 2 * SEAM_PX);
  }
}

// [dx, dy] `follow` has moved since this was asked, client px, in one array reused every frame; `{ el, home }` counts
// from `home`, the box measured before an async snapshot (a layout that moved it meanwhile flew the picture a row off, user report).
const driftOffset = (follow) => {
  const el = follow?.el ?? follow, at = new Float64Array(2);
  const home = follow?.home ?? el?.getBoundingClientRect?.() ?? null;
  return () => {
    if (home && el?.getBoundingClientRect) {
      const now = el.getBoundingClientRect();
      at[0] = now.left - home.left; at[1] = now.top - home.top;
    }
    return at;
  };
};
const shiftCss = (dx, dy) => (dx || dy ? `translate(${dx}px, ${dy}px)` : '');
// A fixed picture's `transform` as `follow` drifts from where it stood when the picture was taken (a toolbar
// re-wrapping above mid-flight), the same string until it moves again.
export const followDrift = (follow) => {
  const offset = driftOffset(follow);
  let dx = 0, dy = 0, css = '';
  return () => {
    const at = offset();
    if (at[0] !== dx || at[1] !== dy) { dx = at[0]; dy = at[1]; css = shiftCss(dx, dy); }
    return css;
  };
};

// `win` and `icon` are client rects; `opening` plays it out of the icon. `done` runs once, as it
// lands or is cancelled. `painter` ({ pad, paint }) draws each frame in place of the warp. Returns `cancel()`.
export function playGenie(shot, win, target, { opening, ms, zIndex = 100005, done, clip = null, follow = null, painter = null } = {}) {
  const icon = genieSink(target);
  const doc = globalThis.document;
  const pad = painter?.pad ?? BOUNDS_PAD_PX;
  const canvas = doc.createElement('canvas');
  // A painter's light (Neon) at 2× at most, as every light canvas (neonLight.js): past it a 3× screen fills 2.25× the pixels.
  const dpr = painter ? Math.min(globalThis.devicePixelRatio || 1, 2) : globalThis.devicePixelRatio || 1;
  // Only as big as the flight inside the viewport: a page-sized canvas cleared and composited every frame stutters.
  // A followed box no `clip` holds may scroll in from past the edge: its room is one viewport more each way.
  const vw = globalThis.innerWidth, vh = globalThis.innerHeight, roomy = !!follow && !clip;
  const minX = roomy ? -vw : 0, minY = roomy ? -vh : 0, maxX = roomy ? 2 * vw : vw, maxY = roomy ? 2 * vh : vh;
  const left = Math.max(minX, Math.floor(Math.min(win.left, icon.left) - pad));
  const top = Math.max(minY, Math.floor(Math.min(win.top, icon.top) - pad));
  const right = Math.min(maxX, Math.ceil(Math.max(win.left + win.width, icon.left + icon.width) + pad));
  const bottom = Math.min(maxY, Math.ceil(Math.max(win.top + win.height, icon.top + icon.height) + pad));
  const w = Math.max(1, right - left), h = Math.max(1, bottom - top);
  canvas.className = GENIE_CANVAS_CLASS;
  canvas.setAttribute('aria-hidden', 'true');
  canvas.width = Math.round(w * dpr);
  canvas.height = Math.round(h * dpr);
  Object.assign(canvas.style, {
    position: 'fixed', left: `${left}px`, top: `${top}px`, width: `${w}px`, height: `${h}px`,
    pointerEvents: 'none', zIndex: String(zIndex),
  });
  // `clip` (a client rect, or an element read live each frame as a layout moves it): the flight never paints outside
  // it — a chat entry stays inside its transcript, a picture inside the view the toolbar above it pushes down.
  const live = typeof clip?.getBoundingClientRect === 'function';
  const cut = (n) => `${Math.max(0, Math.round(n))}px`;
  let cl = NaN, ct = NaN, cw = NaN, ch = NaN;   // the clip last written: a frame that moved nothing writes no style
  const clipRect = () => (live ? clip.getBoundingClientRect() : clip);
  const clipTo = (c, dx, dy, moved) => {
    if (!moved && c.left === cl && c.top === ct && c.width === cw && c.height === ch) return;
    cl = c.left; ct = c.top; cw = c.width; ch = c.height;
    canvas.style.clipPath = `inset(${cut(ct - top - dy)} ${cut(right + dx - cl - cw)} ${cut(bottom + dy - ct - ch)} ${cut(cl - left - dx)})`;
  };
  if (clip) clipTo(clipRect(), 0, 0, true);
  doc.body.appendChild(canvas);
  const ctx = canvas.getContext('2d');
  ctx.setTransform(dpr, 0, 0, dpr, -left * dpr, -top * dpr);
  ctx.imageSmoothingQuality = 'high';
  const side = genieFlowSide(win, icon);
  const progressAt = (t) => (opening ? 1 - easeOutSine(t) : easeInOutSine(t));
  const drift = driftOffset(follow);
  const paint = painter ? (p) => { clear(ctx); painter.paint(ctx, shot, win, icon, side, p); }
    : (p) => paintGenie(ctx, shot, win, icon, side, p);
  // Placed by the drift already on its first frame: the box may have moved while the snapshot was made.
  let dx = 0, dy = 0;
  // Both rects read before either style is written: a read after the write forced a layout every frame.
  const place = () => {
    const at = drift(), c = live ? clipRect() : null, moved = at[0] !== dx || at[1] !== dy;
    if (moved) { dx = at[0]; dy = at[1]; canvas.style.transform = shiftCss(dx, dy); }
    if (live) clipTo(c, dx, dy, moved);
  };
  place();
  paint(progressAt(0));

  let frame = 0;
  let over = false;
  const finish = () => {
    if (over) return;
    over = true;
    globalThis.cancelAnimationFrame?.(frame);
    canvas.remove();
    done?.();
  };
  const t0 = globalThis.performance.now(), span = flightMs(ms, opening);
  const step = (now) => {
    const t = Math.min(1, Math.max(0, (now - t0) / span));
    place();
    paint(progressAt(t));
    if (t >= 1) finish();
    else frame = globalThis.requestAnimationFrame(step);
  };
  frame = globalThis.requestAnimationFrame(step);
  return finish;
}
