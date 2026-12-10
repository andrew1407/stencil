// A skin's canvas follows the page's window: `fn` on every resize, at most once a frame. Shared by lib/creed/sea.js and
// lib/playstencil/wave.js, which call it as the browser's js/utils/frameSync.js onWindowResize; a listener a caller.
export const onWindowResize = (fn) => {
  const win = globalThis;
  let frame = 0;
  const run = () => { frame = 0; fn(); };
  const onResize = () => { if (!frame) frame = win.requestAnimationFrame?.(run) ?? (run(), 0); };
  win.addEventListener?.('resize', onResize, { passive: true });
  return () => { win.removeEventListener?.('resize', onResize); if (frame) win.cancelAnimationFrame?.(frame); };
};
