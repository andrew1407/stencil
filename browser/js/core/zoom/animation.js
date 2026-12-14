import { canvasOrigin, canvasViewport } from '../../utils/viewportMetrics.js';
import { setZoomInputValue } from '../../utils/zoomOverlay.js';
import MOTION from '../../../../common/config/motion.json' with { type: 'json' };

// The zooms that move the scroll offset with the scale (centre, fit, focal point); `zp` is the ZoomPan.

// app.renderedScale is the scale actually on screen; app.scale is kept in sync each frame
// so rapid clicks start from the visual position, not the stale logical target.
const shownScale = (app) => app.renderedScale ?? app.scale;

/** Drops the zoom flight in the air, if any: the scale on screen stays where it is. */
export const stopZoomFlight = (app) => {
  if (app?.zoomAnimRaf) { cancelAnimationFrame(app.zoomAnimRaf); app.zoomAnimRaf = null; }
};

export const zoomAroundCenter = (zp, newScale) => {
  const app = zp.app;
  if (!app.image) return;
  const vp = document.getElementById('canvas-viewport');
  if (!vp) {
    zp.setZoom(newScale);
    return;
  }
  newScale = zp.clampScale(newScale);
  const scaleStart = shownScale(app);
  const scrollX0 = vp.scrollLeft;
  const scrollY0 = vp.scrollTop;

  // Image-space point at the current viewport centre (scaleStart, not app.scale).
  const o0 = canvasOrigin();
  const imgCx = (scrollX0 + vp.clientWidth / 2 - o0.x) / scaleStart;
  const imgCy = (scrollY0 + vp.clientHeight / 2 - o0.y) / scaleStart;

  // Predicted centring margin at the target zoom (0 once the image overflows).
  const o1 = zp.originAt(newScale);
  const scrollX1 = imgCx * newScale - vp.clientWidth / 2 + o1.x;
  const scrollY1 = imgCy * newScale - vp.clientHeight / 2 + o1.y;

  tweenZoom(zp, vp, newScale, scrollX1, scrollY1);
};

// One eased zoom from the scale on screen to `newScale`, the scroll riding to (x1, y1); `done` runs as it lands.
const tweenZoom = (zp, vp, newScale, scrollX1, scrollY1, { duration = 200, done = null } = {}) => {
  const app = zp.app;
  // Any flight in the air is dropped: this one starts from whatever is on screen NOW.
  stopZoomFlight(app);
  const scaleStart = shownScale(app);
  const scrollX0 = vp.scrollLeft;
  const scrollY0 = vp.scrollTop;
  app.canvas.classList.add('zoom-no-transition');
  const ease = t => 1 - (1 - t) * (1 - t); // ease-out-quad

  // Interface motion None (app.zoomInstant, set by the ui): the zoom lands on this frame, no glide.
  const instant = !!app.zoomInstant?.();
  const t0 = performance.now();
  const tick = now => {
    const p = instant ? 1 : Math.min((now - t0) / duration, 1);
    const e = ease(p);

    // app.scale in sync so hit-tests are correct.
    const s = scaleStart + (newScale - scaleStart) * e;
    app.renderedScale = s;
    app.scale = s;

    // Canvas CSS size first — scrollWidth grows with it, so the scroll write is never clamped.
    app.canvas.style.width = (app.canvas.width * s) + 'px';
    app.canvas.style.height = (app.canvas.height * s) + 'px';

    vp.scrollLeft = scrollX0 + (scrollX1 - scrollX0) * e;
    vp.scrollTop = scrollY0 + (scrollY1 - scrollY0) * e;

    setZoomInputValue(Math.round(s * 100));

    if (p < 1) {
      app.zoomAnimRaf = requestAnimationFrame(tick);
    } else {
      app.scale = newScale;
      app.renderedScale = newScale;
      app.canvas.style.width = (app.canvas.width * newScale) + 'px';
      app.canvas.style.height = (app.canvas.height * newScale) + 'px';
      vp.scrollLeft = scrollX1;
      vp.scrollTop = scrollY1;
      setZoomInputValue(Math.round(newScale * 100));
      app.canvas.classList.remove('zoom-no-transition');
      app.zoomAnimRaf = null;
      app.renderer?.requestRedraw?.();
      if (app.image) zp.persistZoom();
      done?.();
    }
  };
  if (instant) tick(t0);
  else app.zoomAnimRaf = requestAnimationFrame(tick);
};

// Fit to window as the user asks for it: the picture grows or shrinks to its fit (ms, eased) and its view slides
// home, then lands through fitToWindow, which records the fit. Instant with no viewport or nothing to change.
export const FIT_ZOOM_MS = MOTION.ui.FIT_ZOOM_MS;
export const zoomToFit = (zp) => {
  const app = zp.app;
  if (!app.image) return;
  const vp = canvasViewport();
  const target = zp.fitScale();
  if (!vp || typeof requestAnimationFrame !== 'function' || Math.abs(shownScale(app) - target) < 1e-4) { zp.fitToWindow(); return; }
  tweenZoom(zp, vp, target, 0, 0, { duration: FIT_ZOOM_MS, done: () => zp.fitToWindow() });
};

// Focal zoom: the image-space point (imgX, imgY) stays under its on-screen position.
// Non-animated (the console API's stencil.zoom(amount, { x, y })).
export const zoomToImagePoint = (zp, newScale, imgX, imgY) => {
  const app = zp.app;
  if (!app.image) return;
  newScale = zp.clampScale(newScale);
  const vp = document.getElementById('canvas-viewport');
  if (!vp) { zp.setZoom(newScale); return; }
  stopZoomFlight(app);
  const scaleStart = shownScale(app);
  // On-screen offset of the focal point, through the centring margins.
  const o0 = canvasOrigin();
  const offX = imgX * scaleStart + o0.x - vp.scrollLeft;
  const offY = imgY * scaleStart + o0.y - vp.scrollTop;
  // The canvas CSS size TRANSITIONS (layout/canvas/cursor.css): mid-flight the browser would
  // clamp the scroll write to the old range and the focal point slides. Suppressed for this step.
  app.canvas.classList.add('zoom-no-transition');
  zp.setZoom(newScale);
  app.renderedScale = newScale;
  const o1 = canvasOrigin();
  vp.scrollLeft = imgX * newScale + o1.x - offX;
  vp.scrollTop = imgY * newScale + o1.y - offY;
  requestAnimationFrame(() => app.canvas.classList.remove('zoom-no-transition'));
};

// Back to a viewAnchor's zoom with its image point centred, eased like a fit; a fitted anchor eases to the fit.
export const zoomToAnchor = (zp, anchor) => {
  const app = zp.app;
  const vp = canvasViewport();
  if (!anchor || anchor.fit) { zoomToFit(zp); return; }
  if (!app.image || !vp || typeof requestAnimationFrame !== 'function') { zp.restoreAnchor(anchor); return; }
  const scale = zp.clampScale(anchor.scale);
  const o = zp.originAt(scale);
  tweenZoom(zp, vp, scale, Math.max(0, anchor.x * scale + o.x - vp.clientWidth / 2),
    Math.max(0, anchor.y * scale + o.y - vp.clientHeight / 2), { duration: FIT_ZOOM_MS });
};
