import { onWindowResize } from '../../../utils.js';
import { subscribe, EVENTS } from '../../../eventBus/appBus.js';

// Keeps the canvas viewport (and the coordinates panel) sized to the available height on
// every geometry change.
export function wireViewportSync(app) {
  const vp = document.getElementById('canvas-viewport');
  const syncViewport = () => {
    if (!vp || document.body.classList.contains('fullscreen-mode')) return;
    app.zoomPan.syncRoom();
  };
  syncViewport();
  // Again after the first paint: before the shell's layout is real the empty editor is
  // slightly too tall (permanent scrollbar).
  if (typeof requestAnimationFrame === 'function') requestAnimationFrame(syncViewport);
  // The measure already discounts the appReveal translate (pan.js layoutTop).
  const shell = document.querySelector('.container');
  shell?.addEventListener('animationend', (e) => {
    if (e.target === shell && e.animationName === 'appReveal') syncViewport();
  });
  onWindowResize(syncViewport);
  // Docking the chat moves body's padding; deferred a frame so the class change is in the layout.
  const syncViewportSoon = () => {
    if (typeof requestAnimationFrame === 'function') requestAnimationFrame(syncViewport);
    else syncViewport();
  };
  // Every row above or beside the frame moves its room when its height changes (the toolbar's
  // rows for a first picture, the size, status and hint lines), so each one is watched.
  if (vp && typeof ResizeObserver === 'function') {
    const watch = new ResizeObserver(syncViewportSoon);
    const rows = [...(vp.closest('.container')?.children ?? []), ...vp.parentElement.children];
    for (const el of rows) if (el !== vp && !el.contains(vp)) watch.observe(el);
  }
  subscribe(EVENTS.chatLayoutChanged, syncViewportSoon);
  // The room eases two ways: the toolbar's fold, and body's padding as a docked chat comes, goes or moves
  // (components/chat/touch.css). The viewport follows each frame by frame rather than jumping when it lands.
  const page = document.body;
  const fold = document.getElementById('controls-body');
  const easing = new Set();
  const easeOf = (e) => (fold && e.target === fold && e.propertyName === 'grid-template-rows' ? 'fold'
    : e.target === page && e.propertyName?.startsWith('padding') ? e.propertyName : null);
  const follow = () => {
    syncViewport();
    if (easing.size) requestAnimationFrame(follow);
  };
  page?.addEventListener('transitionrun', (e) => {
    const key = easeOf(e);
    if (!key || typeof requestAnimationFrame !== 'function') return;
    if (!easing.size) requestAnimationFrame(follow);
    easing.add(key);
  });
  const settle = (e) => {
    const key = easeOf(e);
    if (!key) return;
    easing.delete(key);
    syncViewport();
  };
  page?.addEventListener('transitionend', settle);
  page?.addEventListener('transitioncancel', settle);
}
