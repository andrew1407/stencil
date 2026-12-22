import { notify } from '../../utils.js';
import { editorMemento } from '../historyStack.js';
import { dropCommits } from '../app/pendingCommit.js';
import { keepLineSelection } from '../line/selection.js';
import { pageNaturalSize } from '../settings/units.js';
import { cropAspect, centeredCrop, cropChange, isLandscapeOrientation, scaleLinePoints, snapCropRect, rotateEditQuarter, mirrorEdit } from '../parse/cropGeometry.js';
import { context2d } from './decodeLimit.js';
import { viewerRefuses, viewerLocked } from '../app/viewerLock.js';
import { normalizePageFit } from '../parse/pageFit.js';
import { turnQuarter, turnMirror, NO_TURN } from '../parse/turnGeometry.js';
import { applyTurnTransform, readTurn, sameTurn, turnImageEdit, turnOrNull } from './turn.js';

// Non-destructive crop + mirror + quarter-turn rotation over `originalImage` (never modified), then
// the image turn (`imageTurn`, turn.js); `cropRect` is in rotated-original pixels. Geometry: cropGeometry.js.
export class ImageModel {
  constructor(app) {
    this.app = app;
  }

// Only the aspect is used by cropping.
  #pageCmDims() { return pageNaturalSize(this.app); }

// The crop fit's page aspect in the image's orientation (`landscapeOverride` forces landscape / portrait);
// every other fit keeps the whole picture. Public so storage can default-crop legacy projects.
  defaultCropRect(landscapeOverride, fit = this.app.pageFit) {
    const { width: iw, height: ih } = this.rotatedOriginalDims();
    if (normalizePageFit(fit) !== 'crop') return this.roundRect({ x: 0, y: 0, width: iw, height: ih }, iw, ih);
    const isLandscape = (landscapeOverride == null) ? isLandscapeOrientation(iw, ih) : !!landscapeOverride;
    const dims = this.#pageCmDims();
    const aspect = cropAspect(dims.width, dims.height, isLandscape);
    return this.roundRect(centeredCrop(iw, ih, aspect), iw, ih);
  }

// The pixel space `cropRect` lives in: odd quarter-turns swap width and height.
  rotatedOriginalDims() {
    const img = this.app.originalImage;
    const w = img.width, h = img.height;
    return (this.app.rotationQuarters % 2) ? { width: h, height: w } : { width: w, height: h };
  }

// The untouched bitmap for no turn or mirror, otherwise a freshly-oriented canvas.
  #rotatedOriginalCanvas() {
    const img = this.app.originalImage;
    const q = ((this.app.rotationQuarters % 4) + 4) % 4;
    if (q === 0 && !this.app.mirrored) return img;
    const swap = q % 2 === 1;
    const c = document.createElement('canvas');
    c.width = swap ? img.height : img.width;
    c.height = swap ? img.width : img.height;
    const ctx = context2d(c);
    ctx.translate(c.width / 2, c.height / 2);
    ctx.rotate(q * Math.PI / 2);
    if (this.app.mirrored) ctx.scale(-1, 1);
    ctx.drawImage(img, -img.width / 2, -img.height / 2);
    return c;
  }

// For the crop modal; the stored data URL is returned untouched when not oriented (no re-encode).
  effectiveOriginalDims() { return this.rotatedOriginalDims(); }
  effectiveOriginalDataUrl() {
    if (!this.app.rotationQuarters && !this.app.mirrored) return this.app.imageDataUrl;
    return this.#rotatedOriginalCanvas().toDataURL();
  }

// Integer pixels, clamped inside the rotated original; canonical {w,h} wins over {width,height}.
  roundRect(r, iw = this.rotatedOriginalDims().width, ih = this.rotatedOriginalDims().height) {
    return snapCropRect({ x: r.x, y: r.y, width: r.width, height: r.height }, iw, ih);
  }

// Public so storage can rebuild the view after restoring original + rotation + cropRect. The turn
// and the crop offset are one transform, so no full-size rotated copy is made (the map stays integral).
  rebuildCroppedImage() {
    const app = this.app;
    const img = app.originalImage;
    const r = app.cropRect;
    const q = ((app.rotationQuarters % 4) + 4) % 4;
    const c = document.createElement('canvas');
    c.width = r.width;
    c.height = r.height;
    const ctx = context2d(c);
    applyTurnTransform(ctx, app.imageTurn, r.width, r.height);
    if (q === 0 && !app.mirrored) ctx.drawImage(img, r.x, r.y, r.width, r.height, 0, 0, r.width, r.height);
    else {
      const { width: rw, height: rh } = this.rotatedOriginalDims();
      ctx.translate(rw / 2 - r.x, rh / 2 - r.y);
      ctx.rotate(q * Math.PI / 2);
      if (app.mirrored) ctx.scale(-1, 1);
      ctx.drawImage(img, -img.width / 2, -img.height / 2);
    }
    app.image = c;
    // A same-size reset clears it and its state as a resize does, without a new backing store.
    if (app.canvas.width === r.width && app.canvas.height === r.height && typeof app.ctx?.reset === 'function') app.ctx.reset();
    else {
      app.canvas.width = r.width;
      app.canvas.height = r.height;
    }
  }

// An undo step's crop and turn, when they differ from the ones on screen; false when they match
// (or the step carries none). The rebuild is the one a crop runs: no decode.
  restoreView(m) {
    const app = this.app;
    const r = m.cropRect, c = app.cropRect;
    if (!app.originalImage || !r) return false;
    const q = m.rotationQuarters ?? 0;
    const mirrored = !!m.mirrored;
    const turn = readTurn(m.imageTurn);
    if (q === app.rotationQuarters && mirrored === !!app.mirrored && sameTurn(turn, app.imageTurn) && c && r.x === c.x && r.y === c.y && r.width === c.width && r.height === c.height) return false;
    app.rotationQuarters = q;
    app.mirrored = mirrored;
    app.imageTurn = turn;
    app.cropRect = { x: r.x, y: r.y, width: r.width, height: r.height };
    this.rebuildCroppedImage();
    return true;
  }

// After rotate or crop: one undo step, then the view settles.
  #afterImageGeometryChange(anchor) {
    dropCommits(this.app);
    this.app.history.push(editorMemento(this.app));
    this.settleView({ anchor });
  }

// The picture under the lines changed: the selection stays on its lines, refit (or return to `anchor`'s zoom),
// persist; `sync: false` for a view a peer's layout brought, which the server already holds.
  settleView({ sync = true, anchor = null } = {}) {
    const app = this.app;
    app.currentLine = null;
    keepLineSelection(app);
    if (anchor && app.zoomPan.restoreAnchor) app.zoomPan.restoreAnchor(anchor);
    else app.zoomPan.fitToWindow();
    app.updateInfo();
    app.renderer.redraw();
    app.updateButtons();
    app.updateCoordStatus();
    app.storage.saveSoon();
    if (sync) app.remoteSync.scheduleRemoteSync();
  }

// dir < 0 rotates left (CCW), dir > 0 right (CW); the crop window and every line follow.
  rotateImage(dir, opts) {
    this.#reorient(this.app.quarterTurn, (img) => {
      this.app.imageTurn = turnOrNull(turnQuarter(this.app.imageTurn ?? NO_TURN, dir > 0));
      return rotateEditQuarter(this.app.lines, this.app.cropRect, this.app.rotationQuarters, img.width, img.height, dir > 0);
    }, dir,
    (a, w, h) => (dir > 0 ? { ...a, x: h - a.y, y: a.x } : { ...a, x: a.y, y: w - a.x }), opts);
  }

// `degrees` (clockwise) about `pivot` in shown px, the centre when absent; lines turn along, stopped where
// one would leave the picture. The degrees applied.
  turnImage(degrees, pivot, opts) {
    return turnImageEdit(this, degrees, pivot, opts, { after: (a) => this.#afterImageGeometryChange(a), show: (a) => this.#showView(a) });
  }

// A left-right flip of the shown picture; the crop window and every line follow.
  flipImage(opts) {
    this.#reorient(this.app.mirrorFlip, (img) => {
      const flip = mirrorEdit(this.app.lines, this.app.cropRect, this.app.rotationQuarters, img.width, img.height);
      this.app.mirrored = !this.app.mirrored;
      this.app.imageTurn = turnOrNull(turnMirror(this.app.imageTurn ?? NO_TURN));
      return flip;
    }, 0, (a, w) => ({ ...a, x: w - a.x }), opts);
  }

// One orientation edit: `edit` moves the lines and returns the new window and turn; one undo step.
// `follow` carries the zoom anchor's image point through the same turn, so the zoom survives it.
// `preview`: shown only (core/app/dragPreview.js) — no step, motion, save or sync.
  #reorient(arm, edit, dir, follow, { preview = false } = {}) {
    const app = this.app;
    if (preview ? viewerLocked(app) || !app.originalImage : viewerRefuses(app)) return;
    if (!app.originalImage) {
      notify('Open an image first', 'fail');
      return;
    }
    const anchor = app.zoomPan.viewAnchor?.();
    const { width: w, height: h } = app.cropRect;
    const motion = (!preview && arm?.()) || { play() {} };
    const next = edit(app.originalImage);
    app.rotationQuarters = next.quarters;
    app.cropRect = next.crop;
    this.rebuildCroppedImage();
    const to = anchor && follow(anchor, w, h);
    if (preview) return void this.#showView(to);
    this.#afterImageGeometryChange(to);
    motion.play(dir);
  }

  #showView(anchor) {
    if (anchor) this.app.zoomPan.restoreAnchor(anchor);
    else this.app.zoomPan.fitToWindow();
    this.app.renderer.redraw();
  }

// A crop still at `fromFit`'s default takes the current fit's (crop: the page's aspect, else the
// whole picture), lines kept on the picture; a hand-made crop stays. True when it moved.
  reframe(fromFit) {
    const app = this.app, c = app.cropRect;
    if (!app.originalImage || !c) return false;
    const was = this.defaultCropRect(null, fromFit), next = this.defaultCropRect(null);
    const same = (a, b) => a.x === b.x && a.y === b.y && a.width === b.width && a.height === b.height;
    if (!same(c, was) || same(c, next)) return false;
    const dx = c.x - next.x, dy = c.y - next.y;
    for (const l of app.lines) for (const p of l.points) { p.x += dx; p.y += dy; }
    app.cropRect = next;
    this.rebuildCroppedImage();
    return true;
  }

// No undo step: a fit is not an edit (stc §3); restoreHistoryStep re-frames what it brings back.
  followPageFit(prevFit) {
    if (viewerRefuses(this.app)) return;
    const anchor = this.app.zoomPan.viewAnchor?.();
    if (this.reframe(prevFit)) this.settleView({ anchor });
  }

// With opts.recalc, lines are cleared on an orientation flip or rescaled to the new size.
  applyCrop(rect, opts = {}) {
    const app = this.app;
    if (!app.originalImage || viewerRefuses(app)) return;
    const newRect = this.roundRect(rect);
    if (opts.recalc && app.cropRect) {
      const change = cropChange(app.cropRect, newRect);
      if (change.orientationChanged) app.lines = [];
      else if (change.scale !== 1) scaleLinePoints(app.lines, change.scale);
    }
    app.cropRect = newRect;
    this.rebuildCroppedImage();
    this.#afterImageGeometryChange();
  }
}
