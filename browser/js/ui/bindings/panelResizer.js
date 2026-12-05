import { onWindowResize } from '../../utils/frameSync.js';
// Writes the shared `--coord-panel-width` CSS var (clamped); dragging LEFT widens. A dragged
// width lives as long as the page and is stored nowhere: a reload comes back at the CSS
// default, as the desktop relaunches at its own.
// Under this the layout overflows rather than shrinks.
export const MIN_CANVAS_WIDTH = 320;

// Never past `maxFactor` of the window, the 640 ceiling, or MIN_CANVAS_WIDTH for the canvas.
export const clampPanelWidth = (w, winW, maxFactor = 0.7) =>
  Math.max(240, Math.min(640, Math.round(winW * maxFactor), Math.max(0, winW - MIN_CANVAS_WIDTH), w));

// The width the last drag chose, shared by both handles (the in-flow one and fullscreen's).
let dragged = NaN;

export const wirePanelResizer = (resizer, panel, { maxFactor = 0.7, onStart, onEnd, track = false } = {}) => {
  const clamp = (w) => clampPanelWidth(w, window.innerWidth, maxFactor);
  const setWidth = (w) => document.documentElement.style.setProperty('--coord-panel-width', clamp(w) + 'px');
// `track`: re-clamped against the live window on every resize, keeping the preference. A panel
// never dragged has NO preference and stays on the CSS default, which may span the window.
  const applyDragged = () => { if (Number.isFinite(dragged)) setWidth(dragged); };
  const offResize = track ? onWindowResize(applyDragged) : null;
  let startX = 0, startW = 0, dragging = false;
  const onMove = (e) => { if (dragging) setWidth(startW + (startX - e.clientX)); };
  const release = () => {
    dragging = false;
    resizer.classList.remove('dragging');
    document.body.style.userSelect = '';
    document.removeEventListener('pointermove', onMove);
    document.removeEventListener('pointerup', onUp);
    document.removeEventListener('pointercancel', onUp);
  };
  function onUp() {
    if (!dragging) return;
    release();
    dragged = Math.round(panel.getBoundingClientRect().width);
    onEnd?.();
  }
  // Mouse, pen or touch alike; a second pointer does not restart the drag in flight.
  const onDown = (e) => {
    if (dragging || e.button > 0) return;
    e.preventDefault();
    dragging = true;
    startX = e.clientX;
    startW = panel.getBoundingClientRect().width;
    resizer.classList.add('dragging');
    document.body.style.userSelect = 'none';
    document.addEventListener('pointermove', onMove);
    document.addEventListener('pointerup', onUp);
    document.addEventListener('pointercancel', onUp);
    onStart?.();
  };
  // A double-click gives the width back to the stylesheet's default, both handles' preference with it.
  const onReset = (e) => {
    e.preventDefault();
    dragged = NaN;
    document.documentElement.style.removeProperty('--coord-panel-width');
    onEnd?.();
  };
  if (resizer.style) resizer.style.touchAction = 'none';   // a finger on the handle drags it, never pans the page
  resizer.addEventListener('pointerdown', onDown);
  resizer.addEventListener('dblclick', onReset);
  // Every listener it added, a drag in flight included (dropped where it stands, no onEnd).
  const dispose = () => {
    if (dragging) release();
    resizer.removeEventListener('pointerdown', onDown);
    resizer.removeEventListener('dblclick', onReset);
    offResize?.();
  };
  return { isDragging: () => dragging, dispose };
};
