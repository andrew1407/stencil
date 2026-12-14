// The one canvas a drag's look paints on: laid over the viewport, under the ghost, on one frame clock
// shared by every painter that joins it, and gone with its last painter (a drop, a cancel, Escape, a
// source removed). Painters get the context in CSS px, the frame's ms and the clock's ms.
const Z = '100004';   // under canvas/dragGhost.js's ghost (100005), over every window
const MAX_DT_MS = 50;
// A full-window canvas is cleared and redrawn each frame: past 1.5 device px a CSS px buys no visible edge on a glow.
export const OVERLAY_MAX_DPR = 1.5;

const painters = new Set();
let canvas = null;
let ctx = null;
let frame = 0;
let last = 0;

const raf = (cb) => globalThis.requestAnimationFrame?.(cb) ?? 0;

const mount = () => {
  if (canvas || typeof globalThis.document?.createElement !== 'function' || !document.body) return;
  canvas = document.createElement('canvas');
  canvas.className = 'drag-look-overlay';
  canvas.setAttribute?.('aria-hidden', 'true');
  Object.assign(canvas.style, { position: 'fixed', left: '0', top: '0', width: '100vw', height: '100vh',
    pointerEvents: 'none', zIndex: Z });
  document.body.appendChild(canvas);
  ctx = canvas.getContext?.('2d') ?? null;
};

const unmount = () => {
  if (frame) globalThis.cancelAnimationFrame?.(frame);
  frame = 0;
  last = 0;
  canvas?.remove();
  canvas = null;
  ctx = null;
};

const fit = () => {
  const dpr = Math.min(OVERLAY_MAX_DPR, globalThis.devicePixelRatio || 1);
  const w = Math.round((globalThis.innerWidth || 0) * dpr), h = Math.round((globalThis.innerHeight || 0) * dpr);
  if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  ctx.clearRect(0, 0, w, h);
};

const tick = (now) => {
  frame = 0;
  if (!painters.size) return unmount();
  const dt = last ? Math.min(MAX_DT_MS, now - last) : 16.7;
  last = now;
  if (ctx) fit();
  for (const paint of [...painters]) paint(ctx, dt, now);
  if (painters.size && canvas) frame = raf(tick);
  else unmount();
};

// Returns the leave: the last painter out takes the canvas and its frame with it.
export const joinOverlay = (paint) => {
  painters.add(paint);
  mount();
  if (canvas && !frame) frame = raf(tick);
  return () => {
    painters.delete(paint);
    if (!painters.size) unmount();
  };
};

export const overlayState = () => ({ painters: painters.size, mounted: canvas !== null, frame: frame !== 0 });
