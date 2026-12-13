// `aspect` is injected — the page format the rect is locked to belongs to the controls.
import { centeredCrop, moveCropClamped, resizeCropFromCorner, roundRect, scaleCropCentered }
  from '../lib/image/cropGeometry.js';
import { tweenRect } from '../lib/rectTween.js';

const VIEWPORT_PAD = 10;   // keep in sync with .viewport padding in crop.css

const stageNodes = () => {
  const overlay = document.getElementById('overlay');
  return {
    viewport: document.getElementById('viewport'),
    imgEl: document.getElementById('image'),
    overlay,
    cropBox: document.getElementById('crop-box'),
    previewCanvas: document.getElementById('preview'),
    masks: {
      top: overlay.querySelector('.mask-top'),
      bottom: overlay.querySelector('.mask-bottom'),
      left: overlay.querySelector('.mask-left'),
      right: overlay.querySelector('.mask-right')
    },
  };
};

// The crop box and the four masks around it, for rect `c` at display scale `s`.
const paintCrop = ({ cropBox, masks }, c, s, state) => {
  const left = c.x * s;
  const top = c.y * s;
  const w = c.width * s;
  const h = c.height * s;
  const W = state.imgW * s;
  const H = state.imgH * s;
  Object.assign(cropBox.style, { left: `${left}px`, top: `${top}px`, width: `${w}px`, height: `${h}px` });
  Object.assign(masks.top.style, { left: 0, top: 0, width: `${W}px`, height: `${top}px` });
  Object.assign(masks.bottom.style, { left: 0, top: `${top + h}px`, width: `${W}px`, height: `${H - top - h}px` });
  Object.assign(masks.left.style, { left: 0, top: `${top}px`, width: `${left}px`, height: `${h}px` });
  Object.assign(masks.right.style, { left: `${left + w}px`, top: `${top}px`, width: `${W - left - w}px`, height: `${h}px` });
};

const drawPreview = ({ previewCanvas, imgEl }, state) => {
  const c = state.crop;
  if (!c.width || !c.height) return;
  const ratio = Math.min(320 / c.width, 320 / c.height, 1);
  previewCanvas.width = Math.max(1, Math.round(c.width * ratio));
  previewCanvas.height = Math.max(1, Math.round(c.height * ratio));
  previewCanvas.getContext('2d').drawImage(imgEl, c.x, c.y, c.width, c.height, 0, 0, previewCanvas.width, previewCanvas.height);
};

// Dragging the box moves it, a corner resizes it at the locked aspect. `reanchor` restarts an
// in-progress drag from the current rect, so the next move doesn't snap its size back.
const wireDrag = ({ cropBox }, { state, aspect, toImageSpace, changed }) => {
  let drag = null;
  cropBox.addEventListener('pointerdown', (e) => {
    const corner = e.target.dataset.corner;
    drag = {
      mode: corner != null ? 'resize' : 'move',
      corner: corner != null ? Number(corner) : null,
      start: toImageSpace(e.clientX, e.clientY),
      startCrop: { ...state.crop }
    };
    e.target.setPointerCapture?.(e.pointerId);
    e.preventDefault();
  });

  window.addEventListener('pointermove', (e) => {
    if (!drag) return;
    const p = toImageSpace(e.clientX, e.clientY);
    const moved = drag.mode === 'move'
      ? moveCropClamped(drag.startCrop, p.x - drag.start.x, p.y - drag.start.y, state.imgW, state.imgH)
      : resizeCropFromCorner(drag.startCrop, drag.corner, p.x, p.y, aspect(), state.imgW, state.imgH);
    state.crop = roundRect(moved, state.imgW, state.imgH);
    changed();
  });

  // A cancelled pointer (a touch the browser took over) never sends pointerup.
  const drop = () => { drag = null; };
  window.addEventListener('pointerup', drop);
  window.addEventListener('pointercancel', drop);
  return {
    reanchor: (e) => { if (drag) { drag.startCrop = { ...state.crop }; drag.start = toImageSpace(e.clientX, e.clientY); } },
  };
};

// The view's zoom over the fitted scale: the +/−/fit buttons, and a cursor-anchored step.
const createZoom = ({ viewport, imgEl }, state, layoutOverlay) => {
  const fitToWindow = () => {
    // clientWidth/Height include the padding, so subtract both gutters (plus a small fudge).
    const vw = viewport.clientWidth - VIEWPORT_PAD * 2 - 4;
    // A viewport not laid out yet measures 0, so its inner height is taken from the window.
    const inner = viewport.clientHeight - VIEWPORT_PAD * 2 - 4;
    const vh = inner > 0 ? inner : Math.round(window.innerHeight * 0.72);
    const fit = Math.min(vw / state.imgW, vh / state.imgH);
    state.fitScale = fit > 0 ? fit : 1;
    state.zoom = 1;
    applyZoom();
  };

  const displayScale = () => state.fitScale * state.zoom;

  const applyZoom = () => {
    const s = displayScale();
    imgEl.style.width = `${state.imgW * s}px`;
    imgEl.style.height = `${state.imgH * s}px`;
    document.getElementById('zoom-label').textContent = `${Math.round(s * 100)}%`;
    layoutOverlay();
  };

  const setZoom = (nextZoom, cx, cy) => {
    const clamped = Math.max(0.1, Math.min(nextZoom, 16 / state.fitScale));
    // Keep the image point under the cursor stable, when a cursor is given.
    let anchor = null;
    if (cx != null) {
      const r = imgEl.getBoundingClientRect();
      anchor = { ix: (cx - r.left) / displayScale(), iy: (cy - r.top) / displayScale(), cx, cy };
    }
    state.zoom = clamped;
    applyZoom();
    if (anchor) {
      const vr = viewport.getBoundingClientRect();
      viewport.scrollLeft = anchor.ix * displayScale() - (anchor.cx - vr.left);
      viewport.scrollTop = anchor.iy * displayScale() - (anchor.cy - vr.top);
    }
  };

  document.getElementById('zoom-in').addEventListener('click', () => setZoom(state.zoom * 1.25));
  document.getElementById('zoom-out').addEventListener('click', () => setZoom(state.zoom * 0.8));
  document.getElementById('zoom-fit').addEventListener('click', fitToWindow);
  return { fitToWindow, setZoom };
};

export const createCropStage = ({ state, aspect, onCrop }) => {
  const nodes = stageNodes();
  const { viewport, imgEl, overlay, cropBox } = nodes;

  const resetCrop = () => {
    state.crop = roundRect(centeredCrop(state.imgW, state.imgH, aspect()), state.imgW, state.imgH);
    layoutOverlay();
    renderPreview();
  };

  // The Landscape/Portrait press: the box eases from its old shape to the re-centred one instead
  // of snapping (browser twin: openImageModal.js recenterCrop); any plain layout settles it.
  let flight = null;
  const settle = () => { if (flight) { flight(); flight = null; } };
  const swapCrop = () => {
    const from = { ...state.crop };
    resetCrop();
    if (from.width) flight = tweenRect(from, state.crop, (r) => layoutOverlay(r));
  };

  const { fitToWindow, setZoom } = createZoom(nodes, state, () => layoutOverlay());
  let dragger = null;
  viewport.addEventListener('wheel', (e) => {
    if (!state.imgW) return;
    e.preventDefault();
    // Wheel over the crop rect scales it FROM ITS CENTRE (core scaleCropCentered); elsewhere it
    // zooms the view. A trackpad pinch is a ctrl+wheel event in Chromium, so it flows through too.
    const box = cropBox.getBoundingClientRect();
    const overBox = e.clientX >= box.left && e.clientX <= box.right &&
                    e.clientY >= box.top && e.clientY <= box.bottom;
    if (overBox) {
      const factor = Math.pow(1.0015, -e.deltaY);   // wheel up / pinch out → grow
      state.crop = roundRect(scaleCropCentered(state.crop, factor, aspect(), state.imgW, state.imgH), state.imgW, state.imgH);
      // Re-anchor an in-progress drag so the next pointer-move doesn't snap the size back.
      dragger.reanchor(e);
      layoutOverlay();
      renderPreview();
    } else {
      setZoom(state.zoom * (e.deltaY < 0 ? 1.12 : 0.89), e.clientX, e.clientY);
    }
  }, { passive: false });

  // The viewport reaches its real size a moment after the modal iframe settles: re-fit on
  // resize, but only at the default fit (zoom === 1) so a manual zoom is never clobbered.
  new ResizeObserver(() => { if (state.imgW && state.zoom === 1) { fitToWindow(); layoutOverlay(); } }).observe(viewport);

  const scale = () => (imgEl.getBoundingClientRect().width / state.imgW) || 1;

  // `shown`: a mid-flight rect to draw in place of state.crop (the read-out keeps the real one).
  const layoutOverlay = (shown) => {
    if (!shown) settle();
    paintCrop(nodes, shown || state.crop, scale(), state);
    onCrop?.();
  };
  const renderPreview = () => drawPreview(nodes, state);

  const toImageSpace = (clientX, clientY) => {
    const r = imgEl.getBoundingClientRect();
    const s = scale();
    return { x: (clientX - r.left) / s, y: (clientY - r.top) / s };
  };
  dragger = wireDrag(nodes, { state, aspect, toImageSpace, changed: () => { layoutOverlay(); renderPreview(); } });

  return { imgEl, overlay, fitToWindow, resetCrop, swapCrop, layoutOverlay, renderPreview };
};
