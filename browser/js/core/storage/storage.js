import { PROJECT_ACTION } from '../../worker/messages.js';
import { normalizePageSize } from '../settings/units.js';
import { normalizeCropRect, wireCropRect } from '../layout.js';
import { editorMemento } from '../historyStack.js';
import { createTrailingSave, landZoom } from '../zoom/pan.js';
import { playCanvasArrival, takeCanvasLeave } from '../../ui/motion.js';
import { showImageMissingBanner as paintImageMissingBanner } from '../../ui/shell/imageMissingBanner.js';
import { paintPageSize, paintPageFit, paintDrawingControls, paintVisibilityChecks, paintFormulaFields,
         resetViewportScroll, scrollViewportTo } from '../../ui/panel/layoutControls.js';
import { createThumbnailScheduler } from '../image/thumbnail.js';
import { saveBlockedReason, writeActiveProject } from './save.js';
import { attachProjectsStore, restoreProjects, autoRefreshOnOpen,
         promoteTemporary, clearEditorState, collapseCanvas, markProjectOpened } from './session.js';
import { applyStoredPage, applyStoredDrawing, applyStoredProvenance, applyStoredFormulas, applyStoredTools,
         applyStoredImage, applyImagelessPayload, refuseOversizedImage, adoptStoredLines } from './storedLayout.js';
import { CHANGE, changed } from '../app/changes.js';
import { settleReplacedLines } from '../line/selection.js';
import { adoptOrientation } from '../image/turn.js';
import { flushCommits } from '../app/pendingCommit.js';

// A fit is saved as no zoom (projectMeta.js buildLayoutState) and reopens as the fit, following the room as the page
// settles; a number is a zoom the user chose and is kept, unless it is this frame's fit.
const savedAtFit = (layout, fit) => !layout.zoom || (fit > 0 && Math.abs(layout.zoom - fit) <= 0.005);

// Thin DOM adapter over the DOM-free ProjectsStore for the ACTIVE project. `save()` is a
// no-op in temporary mode.
export class Storage {
  constructor(app) {
    this.app = app;
    this.store = attachProjectsStore(this);
    this.activeId = null;
    this.temporary = false;
    // Incognito NEVER persists — unlike a temporary editor, which promotes to a project when an image loads.
    this.incognito = false;
    // saveHistory() rides this trailing window; flush() forces one now.
    this.saveSoon = createTrailingSave(() => this.save());
    this.thumbs = createThumbnailScheduler(this);
    this.imageReady = Promise.resolve();
  }

  #tempStatusTimer = null;
  #syncTimer = null;
  #commit = null;

  save({ viewOnly = false } = {}) {
    if (this.app.previewHeld) return;   // a drag preview on screen (core/app/dragPreview.js) is not the project
    const blocked = saveBlockedReason(this);
    if (blocked) {
      if (!this.#tempStatusTimer) {
        this.app.showSaveStatus(blocked, 'var(--warning)', 'info');
        this.#tempStatusTimer = setTimeout(() => { this.#tempStatusTimer = null; }, 1500);
      }
      return;
    }

    this.#commit = writeActiveProject(this, { viewOnly });
    this.scheduleSyncBroadcast();
    this.app.stencilSync?.onEdit();
  }

  // Another tab is told only once the last save's write has committed: it reads IndexedDB.
  scheduleSyncBroadcast() {
    const id = this.activeId;
    clearTimeout(this.#syncTimer);
    this.#syncTimer = setTimeout(async () => {
      const commit = this.#commit;
      this.#commit = null;
      if ((await commit) === false) return;
      try {
        this.app.tabs?.projectsChanged({ id, action: PROJECT_ACTION.UPDATED });
      } catch {
        /* coordinator gone — cross-tab sync is best-effort */
      }
    }, 400);
  }

  // After another tab saved: the light path (lines/view only) when the image is unchanged,
  // so line-edits don't re-decode the image or reset the viewport.
  syncActiveFromStorage() {
    if (this.activeId == null) return;
    const proj = this.store.get(this.activeId);
    if (!proj) return;
    const payload = proj.payload || {};
    const sameImage = (payload.image || null) === (this.app.imageDataUrl || null);
    // A crop change keeps the image but resizes the canvas, so it needs the full reload;
    // both sides normalized so a canonical {w,h} stored rect compares equal.
    const sameCrop = JSON.stringify(normalizeCropRect((payload.layout || {}).cropRect)) === JSON.stringify(normalizeCropRect(wireCropRect(this.app.cropRect)));
    if (!sameImage || !sameCrop || !this.app.image) {
      this.loadPayloadIntoApp(payload);
      this.app.showSaveStatus('Synced from another tab', 'var(--accent)', 'refresh');
      return;
    }
    const layout = payload.layout || {};
    this.app.lines = layout.lines || [];
    this.app.history.reset(editorMemento(this.app), this.app.lines.length ? 0 : -1);
    if (layout.showPoints !== undefined) this.app.showPoints = layout.showPoints;
    if (layout.showLines !== undefined) this.app.showLines = layout.showLines;
    paintVisibilityChecks(this.app);
    settleReplacedLines(this.app);
    this.app.renderer.redraw();
    changed(this.app, CHANGE.history, CHANGE.lines, CHANGE.selection);
    this.app.showSaveStatus('Synced from another tab', 'var(--accent)', 'refresh');
  }

  showImageMissingBanner(show) { paintImageMissingBanner(show); }

  restore() { restoreProjects(this); }

  // Guards against stale async image loads if the active project changes mid-load.
  loadProject(id) {
    const proj = this.store.get(id);
    if (!proj) return false;
    flushCommits(this.app); this.app.remoteSync?.flushResult?.();
    this.app.remoteSync?.detach?.();
    this.saveSoon.flush(); this.thumbs.flush();
    this.activeId = id;
    this.temporary = false;
    this.incognito = false;
    this.app.activeProjectId = id;
    markProjectOpened(id);
    // An OPEN arrives the way a loaded file does; the cross-tab sync path shares this method
    // and stays still (a peer's edit must not dissolve the picture under the reader).
    this.loadPayloadIntoApp(proj.payload, { landing: true });
    autoRefreshOnOpen(this, id);
    return true;
  }

  // `landing` plays the arrival once the image is on the canvas — an explicit open only.
  loadPayloadIntoApp(payload, { landing = false } = {}) {
    try {
      const layout = (payload && payload.layout) || {};
      const imageDataUrl = (payload && payload.image) || null;
      const targetId = this.activeId;

      // The same validator as the other adoption paths: an unknown stored name keeps the
      // current page rather than poisoning getPageDimensions.
      const pageSize = normalizePageSize(layout.pageSize);
      if (pageSize) {
        this.app.pageSize = pageSize;
        paintPageSize(pageSize);
      }
      applyStoredPage(this.app, layout);
      paintPageFit(this.app);
      applyStoredDrawing(this.app, layout);
      paintDrawingControls(this.app, layout);
      applyStoredProvenance(this.app, layout);
      applyStoredFormulas(this.app, layout);
      paintFormulaFields(this.app);
      applyStoredTools(this.app, layout);

      this.app.pendingLines = null;
      this.app.pendingImageSize = null;

      if (imageDataUrl) {
        this.imageReady = applyStoredImage(this, targetId, imageDataUrl);
        this.app.originalImage = new Image();
        this.app.originalImage.onload = () => {
          // The user may have switched projects mid-load.
          if (this.activeId !== targetId || refuseOversizedImage(this, this.app.originalImage, layout)) return;
          // Rotation first: defaultCropRect and rebuild both read it.
          adoptOrientation(this.app, layout);
          this.app.cropRect = normalizeCropRect(layout.cropRect) || this.app.imageModel.defaultCropRect();
          this.app.imageModel.rebuildCroppedImage();
          adoptStoredLines(this.app, layout.lines);
          // Empty lines → step -1, so a brand-new project has no phantom undo.
          this.app.history.reset(editorMemento(this.app), this.app.lines.length ? 0 : -1);

          this.app.updateButtons();   // before the fit and the arrival, as the loader's (image/settle.js)
          const zp = this.app.zoomPan;
          landZoom(this.app, () => {
            zp.fitShown = null;   // the last picture's fit names no zoom of this one
            if (savedAtFit(layout, zp.fitScale())) { zp.fitToWindow(); return; }
            zp.setZoom(layout.zoom);
            // BEFORE the arrival, so the dust forms over the slice the user will see.
            scrollViewportTo(layout.scrollLeft, layout.scrollTop);
          });

          this.app.updateInfo();
          this.app.renderer.redraw();
          // Same beat as the file loader: in THIS tick, or a frame of the finished image flashes first.
          if (landing) playCanvasArrival(this.app.canvas, { layers: this.app.renderer.layers() });
          this.app.updateCoordStatus();
          // The selection resets and the table lists this project's last line, or empties: it kept the last project's.
          settleReplacedLines(this.app);
          this.showImageMissingBanner(false);
          this.app.showSaveStatus('Project loaded', 'var(--accent)', 'refresh');
        };
        this.app.originalImage.src = imageDataUrl;
      } else {
        applyImagelessPayload(this, layout);
      }
    } catch (e) {
      console.warn('Could not load project payload:', e);
    }
  }

  // `keepChat`: the assistant resetting MID-TURN keeps the exchange that asked for it. `incognito`: an emptied
  // incognito editor stays incognito. `replacing`: a decoded picture takes the canvas at once, so none is copied.
  newTemporary({ keepChat = false, incognito = false, replacing = false } = {}) {
    flushCommits(this.app); this.app.remoteSync?.flushResult?.();
    this.app.remoteSync?.detach?.();
    this.saveSoon.flush(); this.thumbs.flush();
    this.activeId = null;
    this.temporary = true;
    this.incognito = !!incognito;
    this.app.activeProjectId = null;
    // Chat persistence (§12): no project to file a chat under → a fresh scope.
    if (!keepChat) this.app.chatPersistence?.projectOpened(null);
    // The selected-line bar leaves first and the picture after its space has shut (user report: the dust was cut).
    // Boot starts blank: no dust/hold when there was nothing on screen.
    const leave = takeCanvasLeave(this.app, !!this.app.image, () => {
      if (this.app.ctx) this.app.ctx.clearRect(0, 0, this.app.canvas.width, this.app.canvas.height);
      collapseCanvas(this.app);   // or the "+ Blank image" card lands off-centre
      resetViewportScroll();
      this.app.renderer.redraw();
    }, { after: this.app.hideSelectionPanels?.()?.finished, keep: !replacing });
    // The view's state now: a picture landing within the wait must not take the emptied one's scale.
    Object.assign(this.app, { scale: 1, renderedScale: null });
    this.app.zoomPan?.setZoomInputValue(100);
    clearEditorState(this.app);
    this.showImageMissingBanner(false);
    this.app.updateInfo();
    this.app.updateButtons();
    this.app.coordTable.update();
    leave();
  }

  promoteTemporaryToProject() { return promoteTemporary(this); }

}
