// The hover magnifiers over a thumbnail, one floating box each on <body>: a project row's grows near the cursor by
// its picture's own scale, a chat thumbnail's stands above or below it (the panel clips its own overflow). Both
// come and go as a tip does and double while Alt is held. Extension twin: browser-extension/src/lib/chat/ui.js
// wireThumbPreview.
import { placeNearCursor, onWindowResize } from '../../utils.js';
import { surfaceOut, settleSurface } from '../motion/surface/surfaces.js';
import { rectCenter, TIP_DUST_IN_MS, TIP_DUST_OUT_MS, tipIn, tipCopyAway } from '../motion/control/tips.js';
import { menuAway, pointBox } from '../motion/genie/window.js';

// Back into `home` (its thumbnail): the dust, a copy's flight, or Sliding's pour, whichever plays.
const leaveInto = (box, home, ms = TIP_DUST_OUT_MS) =>
  surfaceOut(box, home, { ms }) || tipCopyAway(box) || menuAway(box, pointBox(home));

// Magnified hover preview for project-row thumbnails: one reused floating element and the
// Alt-doubling state every row shares.
export const createThumbZoom = () => {
  const PREVIEW_ZOOM = 1.67;
  // A glance, not a lightbox. Mirrored by the backstop in components/projects/projects.css.
  const PREVIEW_MAX_VW = 0.25;
  const PREVIEW_MAX_VH = 0.20;
  let zoomEl = null;
  const ensureZoom = () => {
    if (zoomEl) return zoomEl;
    zoomEl = document.createElement('div');
    zoomEl.className = 'project-thumb-zoom';
    zoomEl.innerHTML = '<img alt="">';
    document.body.appendChild(zoomEl);
    return zoomEl;
  };
  // Sand on the shared short tip clock — a sweep across rows re-triggers it fast.
  const ZOOM_DUST_IN_MS = TIP_DUST_IN_MS;
  const ZOOM_DUST_OUT_MS = TIP_DUST_OUT_MS;
  let zoomPoint = null;
  const hideZoom = () => {
    if (zoomEl) {
      if (zoomEl.style.display !== 'none') leaveInto(zoomEl, zoomPoint, ZOOM_DUST_OUT_MS);
      else settleSurface(zoomEl);
      zoomEl.style.display = 'none';
      zoomSize = null;
    }
    zoomPoint = null;
  };
  // Switching window never fires the row's mouseleave (chatView hideThumbPreview parity).
  window.addEventListener('blur', hideZoom);
  // Holding Alt doubles the glance (chat thumbs, extension, desktop too): factor 2 on the
  // zoom cap AND the viewport ceilings.
  let zoomSize = null;
  let zoomAlt = false;
  // A keyup is lost when a docked DevTools pane holds focus; blur always fires, so it un-sticks Alt.
  window.addEventListener('blur', () => { zoomAlt = false; });
  // The size change is a re-formation: replay the entrance in every motion mode, not the dust alone.
  const replayZoomIn = () => {
    if (!zoomEl || zoomEl.style.display === 'none' || !zoomPoint) return;
    tipIn(zoomEl, zoomPoint, ZOOM_DUST_IN_MS);
  };
  const applyZoomScale = () => {
    if (!zoomEl || !zoomSize || zoomEl.style.display === 'none') return;
    const f = zoomAlt ? 2 : 1;
    const scale = Math.min(PREVIEW_ZOOM * f,
      (window.innerWidth * PREVIEW_MAX_VW * f) / zoomSize.nw,
      (window.innerHeight * PREVIEW_MAX_VH * f) / zoomSize.nh);
    // The xl class doubles the CSS vw/vh caps too, or they clamp the width right back.
    zoomEl.classList.toggle('project-thumb-zoom-xl', zoomAlt);
    const img = zoomEl.querySelector('img');
    img.style.width = `${Math.round(zoomSize.nw * scale)}px`;
    img.style.height = `${Math.round(zoomSize.nh * scale)}px`;
  };
  // The resized box is re-placed at the last cursor point, or it overflows until the next move.
  const altZoom = on => { zoomAlt = on; applyZoomScale(); positionZoom(); replayZoomIn(); };
  window.addEventListener('keydown', e => { if (e.key === 'Alt' && !e.repeat) altZoom(true); });
  window.addEventListener('keyup', e => { if (e.key === 'Alt') altZoom(false); });
  // Re-crops the box into the window as it actually is; on show and resize, not per
  // mousemove (a style write before every measure forced a layout per move).
  const ZOOM_EDGE = 8;
  const applyZoomCaps = () => {
    if (!zoomEl) return;
    zoomEl.style.maxWidth = `${Math.max(0, window.innerWidth - ZOOM_EDGE * 2)}px`;
    zoomEl.style.maxHeight = `${Math.max(0, window.innerHeight - ZOOM_EDGE * 2)}px`;
  };
  onWindowResize(applyZoomCaps);
  // An overflowing height pins to the bottom edge rather than flipping above.
  let zoomCursor = null;
  const positionZoom = e => {
    if (e) zoomCursor = [e.clientX, e.clientY];
    if (!zoomEl || !zoomCursor || zoomEl.style.display === 'none') return;
    placeNearCursor(zoomEl, zoomCursor[0], zoomCursor[1], { edge: ZOOM_EDGE, clampY: true });
  };
  const enableThumbZoom = thumbEl => {
    thumbEl.addEventListener('mouseenter', e => {
      const img = thumbEl.querySelector('img');
      if (!img || !img.src) return;
      const z = ensureZoom();
      const zImg = z.querySelector('img');
      zImg.src = img.src;
      // One scale factor for both axes: independent max-width/max-height clamping squashes
      // a portrait thumb into a letterboxed landscape box.
      zoomSize = {
        nw: img.naturalWidth || img.width || 160,
        nh: img.naturalHeight || img.height || 160,
      };
      zoomAlt = e.altKey;
      zoomPoint = rectCenter(thumbEl);
      z.style.display = 'block';
      applyZoomCaps();
      applyZoomScale();
      positionZoom(e);
      tipIn(z, zoomPoint, ZOOM_DUST_IN_MS);
    });
    thumbEl.addEventListener('mousemove', positionZoom);
    thumbEl.addEventListener('mouseleave', hideZoom);
  };
  return { enableThumbZoom, hideZoom };
};

// The chat thumbnail's magnifier: one preview element app-wide.
let thumbPreviewEl = null;
const previews = new WeakMap();   // box → { place(), home(), shown }
// It comes and goes as a tip does, out of and back into its thumbnail: the dust, Sliding's pour, Transition's
// grow; it only faded in and vanished (user report). The leave plays before the box goes: each takes its own copy.
export const hideThumbPreview = () => {
  const box = thumbPreviewEl;
  thumbPreviewEl = null;
  if (!box) return;
  const state = previews.get(box);
  const home = state?.home();
  if (home && state.shown) leaveInto(box, home);
  box.remove();
};
// Switching window never fires mouseleave, so hide on blur. Alt held doubles the glance
// (chat-thumb-preview-xl), re-places the open preview and plays its entrance again at the new size.
if (typeof window !== 'undefined') {
  window.addEventListener('blur', hideThumbPreview);
  const altPreview = (on) => {
    if (!thumbPreviewEl) return;
    if (thumbPreviewEl.classList.contains('chat-thumb-preview-xl') === on) return;
    thumbPreviewEl.classList.toggle('chat-thumb-preview-xl', on);
    const state = previews.get(thumbPreviewEl);
    state?.place();
    if (state?.shown) tipIn(thumbPreviewEl, state.home());
  };
  window.addEventListener('keydown', (e) => { if (e.key === 'Alt' && !e.repeat) altPreview(true); });
  window.addEventListener('keyup', (e) => { if (e.key === 'Alt') altPreview(false); });
  window.addEventListener('scroll', hideThumbPreview, { capture: true });   // once: a scroll anywhere hides the one preview
}
export const wireThumbPreview = (img, caption = '') => {
  const place = (box) => {
    // Measured from the corner: a fixed auto-width box only gets the room right of its `left`.
    box.style.left = '0px';
    box.style.top = '0px';
    const r = img.getBoundingClientRect();
    const b = box.getBoundingClientRect();
    const left = Math.max(8, Math.min(r.left, window.innerWidth - b.width - 8));
    const above = r.top - b.height - 10;
    const top = above >= 8 ? above : Math.min(r.bottom + 10, window.innerHeight - b.height - 8);
    box.style.left = `${Math.round(left)}px`;
    box.style.top = `${Math.round(Math.max(8, top))}px`;
    box.style.transformOrigin = above >= 8 ? 'center bottom' : 'center top';   // the thumbnail's side
    const state = previews.get(box);
    const isAppearing = !state.shown;   // a re-place (Alt) moves it, never replays its entrance
    state.shown = true;
    box.classList.add('chat-thumb-preview-in');
    const home = rectCenter(img);
    if (isAppearing) tipIn(box, home);
  };
  img.addEventListener('mouseenter', (e) => {
    hideThumbPreview();
    const box = document.createElement('div');
    box.className = 'chat-thumb-preview';
    if (e.altKey) box.classList.add('chat-thumb-preview-xl');
    const big = document.createElement('img');
    big.src = img.src;
    big.alt = '';
    box.appendChild(big);
    if (caption) {
      const cap = document.createElement('span');
      cap.className = 'chat-thumb-preview-cap';
      cap.textContent = caption;
      box.appendChild(cap);
    }
    document.body.appendChild(box);
    thumbPreviewEl = box;
    previews.set(box, { place: () => place(box), home: () => rectCenter(img), shown: false });
    // Measure only once the picture has its size.
    if (big.complete) place(box); else big.addEventListener('load', () => place(box), { once: true });
  });
  img.addEventListener('mouseleave', hideThumbPreview);
  img.addEventListener('click', hideThumbPreview);
};
