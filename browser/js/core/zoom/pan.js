import { core } from '../abi/stencilCore.js';
import { zoomAroundCenter, zoomToFit, zoomToImagePoint } from './animation.js';
import {
  canvasOrigin, canvasViewport, availContentHeight, availContentWidth, viewportChromeY, settledContentHeight,
  originAt, syncViewportHeight, syncCoordPanelHeight, sizeAtOnce,
} from '../../utils/viewportMetrics.js';
import {
  updateZoomRectOverlay, hideZoomRectOverlay, updateRectDrawOverlay, setZoomInputValue,
} from '../../utils/zoomOverlay.js';


// The centring-margin term every viewport→image conversion needs.
export { canvasOrigin };

// The zoom range as scales, 5%–3200%: the fallback twin of core/state/zoomPan.hpp
// ZOOM_MIN / ZOOM_MAX, which the wasm core reports itself once loaded.
const ZOOM_MIN = 0.05;
const ZOOM_MAX = 32;
export const zoomMin = core.bind('zoomMin', () => ZOOM_MIN);
export const zoomMax = core.bind('zoomMax', () => ZOOM_MAX);

// One − / + press or zoom key, a double press or Shift, and one held tick: the fallback twins of
// core/state/zoomPan.hpp ZOOM_PRESS_STEP, ZOOM_PRESS_STEP_BIG, ZOOM_HOLD_STEP.
export const ZOOM_PRESS_STEP = 0.25;
export const ZOOM_PRESS_STEP_BIG = 1.0;
export const ZOOM_HOLD_STEP = 0.05;
// `step` scale units as given up to 100%, times the scale above it (core/state/zoomPan.cpp zoomStepAt).
export const zoomStepAt = core.bind('zoomStepAt', (scale, step) => step * Math.max(1, scale));

// A swept image-space rect filling the availW x availH viewport, centred, capped at ZOOM_MAX:
// the fallback twin of core/state/zoomPan.cpp rectZoom.
export const rectZoom = (x1, y1, rectW, rectH, availW, availH) => {
  const scale = Math.max(ZOOM_MIN, Math.min(ZOOM_MAX, availW / rectW, availH / rectH));
  return {
    scale,
    scrollLeft: Math.max(0, x1 * scale - (availW - rectW * scale) / 2),
    scrollTop: Math.max(0, y1 * scale - (availH - rectH * scale) / 2),
  };
};

// The same range in the whole percents the zoom input takes.
export const zoomPercentBounds = () => ({ min: Math.round(zoomMin() * 100), max: Math.round(zoomMax() * 100) });

// Trailing-edge: a wheel/hold burst writes the final zoom once instead of a full layout +
// thumbnail write per notch.
export const ZOOM_SAVE_DEBOUNCE_MS = 400;

// Only the last call in a burst runs `run`, after `delay` of quiet; `flush()` runs a pending
// save NOW, `pending()` answers whether one is armed. Timers injectable.
export const createTrailingSave = (run, { delay = ZOOM_SAVE_DEBOUNCE_MS,
                                          setTimer = setTimeout, clearTimer = clearTimeout } = {}) => {
  let timer = null;
  const fire = () => { timer = null; run(); };
  const call = () => {
    if (timer !== null) clearTimer(timer);
    timer = setTimer(fire, delay);
  };
  call.flush = () => { if (timer === null) return; clearTimer(timer); fire(); };
  call.pending = () => timer !== null;
  return call;
};

export class ZoomPan {
  constructor(app) {
    this.app = app;
    // The single debounced persistence path for every zoom route: a burst saves once, at its end.
    this.persistZoom = createTrailingSave(() => { if (this.app.image) this.app.storage.save({ viewOnly: true }); });
  }

  // The shared C++ core (wasm) clampScale when loaded; the JS bound is the reference + fallback.
  clampScale = core.bind('clampScale', s => Math.max(ZOOM_MIN, Math.min(ZOOM_MAX, s)));

  updateZoomRectOverlay() { updateZoomRectOverlay(this.app.zoomRectStart, this.app.zoomRectEnd); }
  hideZoomRectOverlay() { hideZoomRectOverlay(); }
  updateRectDrawOverlay() { updateRectDrawOverlay(this.app.rectDrawStart, this.app.rectDrawEnd); }
  setZoomInputValue(percent) { setZoomInputValue(percent); }
  availContentHeight() { return availContentHeight(); }
  availContentWidth() { return availContentWidth(); }
  viewportChromeY() { return viewportChromeY(); }
  originAt(scale) { return originAt(this.app.canvas, scale); }
  syncViewportHeight() { return syncViewportHeight(); }
  syncCoordPanelHeight() { syncCoordPanelHeight(); }

  zoomAroundCenter(newScale) { zoomAroundCenter(this, newScale); }
  // The user's fit: eased to the fit scale, then fitToWindow (which a load or a refit calls directly).
  zoomToFit() { zoomToFit(this); }
  // One press of `step` toward `sign` (+1 in, −1 out), proportional above 100%.
  stepZoom(sign, step) { this.zoomAroundCenter(this.app.scale + sign * zoomStepAt(this.app.scale, step)); }
  zoomToImagePoint(newScale, imgX, imgY) { zoomToImagePoint(this, newScale, imgX, imgY); }

  setZoom(newScale, persist = true) {
    if (!this.app.image) return;
    newScale = this.clampScale(newScale);
    this.app.scale = newScale;
    // The on-screen tracker moves with it, or the next focal zoom measures its start from a
    // scale the canvas no longer has.
    this.app.renderedScale = newScale;
    this.app.canvas.style.width = (this.app.canvas.width * newScale) + 'px';
    this.app.canvas.style.height = (this.app.canvas.height * newScale) + 'px';
    // Not for the zoom but for the room: a reflowed toolbar moves the viewport's top.
    this.syncViewportHeight();
    this.setZoomInputValue(Math.round(newScale * 100));
    // The marks overlay's resolution follows the zoom.
    this.app.renderer?.requestRedraw?.();
    // Debounced (createTrailingSave): a burst writes once, at its end.
    if (persist && this.app.image) this.persistZoom();
  }

  // The scale that fits the picture in the frame's content box right now, off the SAME
  // measurements syncViewportHeight() sizes the viewport to (fixed insets clip the fit). `measured`: the room
  // syncViewportHeight() just read and returned, so syncRoom reads it once.
  fitScale(measured = null) {
    const availW = this.availContentWidth();
    const availH = Math.max(1, settledContentHeight(measured) - this.viewportChromeY());
    // A small picture is magnified to fill the frame, as the desktop's fit does.
    const fit = this.clampScale(Math.min(availW / this.app.image.width, availH / this.app.image.height));
    // Round DOWN to the 1% the zoom input shows: rounding up re-introduces the overflow
    // (619px at 0.7754 → 0.78 → 3px clipped).
    return Math.floor(fit * 100) / 100;
  }

  // The zoom and the image point under the viewport's centre; `fit` while the picture sits at its fit.
  viewAnchor() {
    const app = this.app;
    const scale = app.renderedScale ?? app.scale;
    if (!app.image || !(scale > 0)) return null;
    const vp = canvasViewport();
    const o = canvasOrigin();
    return {
      scale, fit: Math.abs(scale - this.fitScale()) < 1e-6,
      x: vp ? (vp.scrollLeft + vp.clientWidth / 2 - o.x) / scale : app.image.width / 2,
      y: vp ? (vp.scrollTop + vp.clientHeight / 2 - o.y) / scale : app.image.height / 2,
    };
  }

  // Back to an anchor's zoom with image point (x, y) centred; a fitted picture refits instead.
  restoreAnchor(anchor) {
    const app = this.app;
    if (!app.image) return;
    if (!anchor || anchor.fit) { this.fitToWindow(); return; }
    if (app.zoomAnimRaf) { cancelAnimationFrame(app.zoomAnimRaf); app.zoomAnimRaf = null; }
    app.canvas.classList?.add('zoom-no-transition');
    this.setZoom(anchor.scale);
    const vp = canvasViewport();
    if (vp) {
      const o = canvasOrigin();
      vp.scrollLeft = Math.max(0, anchor.x * app.scale + o.x - vp.clientWidth / 2);
      vp.scrollTop = Math.max(0, anchor.y * app.scale + o.y - vp.clientHeight / 2);
    }
    const settle = () => app.canvas.classList?.remove('zoom-no-transition');
    if (typeof requestAnimationFrame === 'function') requestAnimationFrame(settle);
    else settle();
  }

  // `fit`: the fit scale when the caller has just measured it (followFit), so the room is read once.
  fitToWindow(fit = this.app.image ? this.fitScale() : 0) {
    if (!this.app.image) return;
    this.setZoom(fit);

    const viewport = document.getElementById('canvas-viewport');
    if (viewport) {
      viewport.scrollLeft = 0;
      viewport.scrollTop = 0;
    }
    this.fitShown = this.app.scale;
    // A first picture reflows the toolbar AFTER its load fits it (settle.js, then updateInfo),
    // so the room is read again next frame and the fit follows it while nothing else moved the zoom.
    if (typeof requestAnimationFrame === 'function') requestAnimationFrame(() => this.followFit());
  }

  // A picture still at the fit it was given refits when its room changed (a row above grew late: a skin's toolbar,
  // the size line); a zoom the user chose is left alone.
  followFit(measured = null) {
    const scale = this.app.scale;
    if (!this.app.image || this.fitShown == null || scale !== this.fitShown) return;
    const fit = this.fitScale(measured);
    if (fit !== scale) this.fitToWindow(fit);
  }

  // The view re-measured after its room changed: the viewport, the panel, and a picture still at its fit.
  // The room syncViewportHeight() measured is the one the fit reads: one availContentHeight() per sync.
  syncRoom() { const room = this.syncViewportHeight(); this.syncCoordPanelHeight(); this.followFit(room); }
}

// A landing picture takes its size at once: an arrival measured mid-ease flew in at another shape and snapped
// (user report). `apply` sets the zoom.
export const landZoom = (app, apply) => sizeAtOnce(app.canvas, apply);
