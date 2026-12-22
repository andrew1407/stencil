// The image turn on the app: its wire form, the canvas transform that draws it, and the turn edit
// (lines follow, stopped at the image edge). Geometry: parse/turnGeometry.js; twin of the turn in
// core/raster/imageOps (turnImageRGBA) and core/geometry/turnGeometry.
import { NO_TURN, isTurned, normalizeDegrees, turnEdit } from '../parse/turnGeometry.js';
import { viewerLocked, viewerRefuses } from '../app/viewerLock.js';
import { notify } from '../../utils.js';
import { commitLater } from '../app/pendingCommit.js';

// Degrees one wheel tick or arrow press tilts the picture by.
export const TILT_STEP_DEG = 3;

// The app's turn, or null for none: a layout, memento and export carry no key for an unturned picture.
export const turnOrNull = (t) => (isTurned(t) ? { degrees: t.degrees, dx: t.dx, dy: t.dy } : null);

// Wire → the app's turn; null for none or anything that is not three finite numbers.
export const readTurn = (v) => {
  if (!v || typeof v !== 'object') return null;
  const { degrees, dx, dy } = v;
  if (![degrees, dx, dy].every((n) => typeof n === 'number' && Number.isFinite(n))) return null;
  return turnOrNull({ degrees: normalizeDegrees(degrees), dx, dy });
};

// A stored layout's orientation: the quarter turns, the mirror and the image turn.
export const adoptOrientation = (app, layout) => {
  app.rotationQuarters = Number.isInteger(layout.rotationQuarters) ? layout.rotationQuarters : 0;
  app.mirrored = layout.mirrored === true;
  app.imageTurn = readTurn(layout.imageTurn);
};

export const sameTurn = (a, b) => {
  const x = a ?? NO_TURN, y = b ?? NO_TURN;
  return x.degrees === y.degrees && x.dx === y.dx && x.dy === y.dy;
};

// Set before any other transform: what follows draws the unturned w × h picture, clipped to it so
// the uncovered corners stay transparent (core turnImageRows samples the crop alone).
export const applyTurnTransform = (ctx, turn, w, h) => {
  if (!isTurned(turn)) return;
  ctx.translate(w / 2 + turn.dx, h / 2 + turn.dy);
  ctx.rotate(turn.degrees * Math.PI / 180);
  ctx.translate(-w / 2, -h / 2);
  ctx.beginPath();
  ctx.rect(0, 0, w, h);
  ctx.clip();
};

// `degrees` about `pivot` (shown px; the centre when absent), lines turning along. `burst` (a wheel
// or key-repeat run) commits one undo step after the run; `preview` shows it only. The degrees applied.
export const turnImageEdit = (model, degrees, pivot, { preview = false, burst = false } = {}, hooks) => {
  const app = model.app;
  if (preview ? viewerLocked(app) || !app.originalImage : viewerRefuses(app)) return 0;
  if (!app.originalImage || !app.cropRect) { notify('Open an image first', 'fail'); return 0; }
  const { width: w, height: h } = app.cropRect;
  const p = pivot && Number.isFinite(pivot.x) && Number.isFinite(pivot.y) ? pivot : { x: w / 2, y: h / 2 };
  const { applied, turn } = turnEdit(app.lines, app.imageTurn ?? NO_TURN, degrees, p.x, p.y, w, h);
  if (!applied) return 0;
  const anchor = app.zoomPan.viewAnchor?.();
  app.imageTurn = turnOrNull(turn);
  if (burst && !preview) {
    showOnNextFrame(app, () => { model.rebuildCroppedImage(); hooks.show(anchor); });
    commitLater(app, 'turn', () => { flushTurnShow(app); hooks.after(app.zoomPan.viewAnchor?.()); });
    return applied;
  }
  model.rebuildCroppedImage();
  if (preview) { hooks.show(anchor); return applied; }
  hooks.after(anchor);
  return applied;
};

// A burst's picture is rebuilt once a frame, for the newest turn: each rebuild is a full-size canvas.
// Any other edit of the turn, or a new picture, makes the pending one moot. Without rAF (node) it runs now.
const shows = new WeakMap();   // app → { id, turn, image, run }
const showOnNextFrame = (app, run) => {
  const raf = globalThis.requestAnimationFrame;
  if (typeof raf !== 'function') { shows.delete(app); run(); return; }
  const id = shows.get(app)?.id || raf(() => { if (shows.get(app)?.id === id) flushTurnShow(app); });
  shows.set(app, { id, turn: app.imageTurn, image: app.originalImage, run });
};

const flushTurnShow = (app) => {
  const show = shows.get(app);
  if (!show) return;
  shows.delete(app);
  globalThis.cancelAnimationFrame?.(show.id);
  if (app.imageTurn === show.turn && app.originalImage === show.image) show.run();
};
