// A toolbar action shown on the canvas while a drag hovers it, and taken back when the drag leaves:
// show() snapshots the editor (lines, view, flags, selection, zoom) and a previewer changes it in
// place; hide() puts the snapshot back. Nothing shown is pushed to history, saved, synced or
// announced. Desktop twin: desktop/src/app/drag/toolbarDrags.{hpp,cpp}.
import { sameFilter } from '../historyStack.js';
import { zoomToFit, zoomToAnchor } from '../zoom/animation.js';
import { canEdit } from './viewerLock.js';
import { canFollowToolbarColor, followToolbarColor } from '../line/toolbarColor.js';
import { applyLineChange } from '../line/selection.js';

// Restored through settings.preview: the model field and a repaint, no mirror, step or save.
const FLAGS = ['imageFilter', 'filterColor', 'compareMode', 'showPoints', 'showLines', 'style'];
// The flags a preview also shows on the toolbar, put back there too.
const SHOWN = ['style'];
const noMarks = () => ({ selectedLineIdx: -1, selectedLines: [], coordLineIdx: -1, focusedPtIdx: -1,
  hoveredPtIdx: -1, hoverPt: null, hoverLineIdx: -1, listHoverLineIdx: -1, currentLine: null });
const MARKS = Object.keys(noMarks());

// While a preview is on screen the project is not: saves pending from before run first, a save
// asked meanwhile is dropped, and a server push waits until the snapshot is back.
const hold = (app) => {
  app.storage?.saveSoon?.flush?.();
  app.zoomPan?.persistZoom?.flush?.();
  app.previewHeld = true;
};
const release = (app) => {
  app.previewHeld = false;
  if (!app.previewPushWaits) return;
  app.previewPushWaits = false;
  app.remoteSync?.scheduleRemoteSync?.();
};
/** True when a push must wait for the preview to end (it is then re-armed by the release). */
export const pushWaitsForPreview = (app) => (app.previewHeld ? (app.previewPushWaits = true) : false);
/** A change from outside (a peer, another tab, the watched file) lands on the real state: the preview
 *  on screen is taken back first, and the drag shows it again, on the new state, at its next move. */
export const endDragPreview = (app) => { app?.endDragPreview?.(); };

const take = (app) => ({
  lines: app.lines, pageFit: app.pageFit,
  view: { cropRect: app.cropRect, rotationQuarters: app.rotationQuarters, mirrored: !!app.mirrored },
  flags: Object.fromEntries(FLAGS.map((k) => [k, app[k]])),
  marks: Object.fromEntries(MARKS.map((k) => [k, app[k]])),
  anchor: app.zoomPan?.viewAnchor?.() ?? null,
});

// `view`: how the previewer moved the zoom — 'snap' (the picture changed shape) or 'glide' (a fit).
const putBack = (app, s, view) => {
  app.strokeFx?.cancel?.();
  Object.assign(app, s.marks);
  app.lines = s.lines;
  app.pageFit = s.pageFit;
  for (const k of FLAGS) if (app[k] !== s.flags[k]) app.settings.preview(k, s.flags[k], { shown: SHOWN.includes(k) });
  const moved = !!app.imageModel?.restoreView?.(s.view);
  if (view === 'glide') zoomToAnchor(app.zoomPan, s.anchor);
  else if ((moved || view) && s.anchor) app.zoomPan.restoreAnchor(s.anchor);
  app.renderer?.redraw?.();
};

// `preview(app)` changes the editor in place and answers how its view comes back ('snap',
// 'glide' or nothing). Each show takes a fresh snapshot, each hide restores it.
export const createDragPreview = (app, preview) => {
  let saved = null;
  let view = null;
  let shownLines = null;
  // The snapshot let go; `restore` puts it back first (hide), before a held push may run.
  const drop = (restore) => {
    const s = saved;
    saved = null;
    if (app.endDragPreview === hide) app.endDragPreview = null;
    if (restore) putBack(app, s, view);
    release(app);
  };
  // Lines replaced since the show came from outside: they stay, and so does the view they brought.
  const hide = () => { if (saved) drop(app.lines === shownLines); };
  return {
    get shown() { return saved !== null; },
    show() {
      if (saved) return;
      app.endDragPreview?.();   // one preview on screen: another's snapshot would capture this one's state
      hold(app);
      saved = take(app);
      app.endDragPreview = hide;
      view = 'snap';
      shownLines = app.lines;
      try { view = preview(app) || null; } catch { shownLines = app.lines; hide(); }
      shownLines = app.lines;
    },
    hide,
    // Released on the canvas: the snapshot back, then the action itself, so history records it
    // once. `keep` leaves what is shown (a fit) and lets `act` persist it.
    commit(act, { keep = false } = {}) {
      if (keep && saved) drop(false); else hide();
      act?.();
    },
    cancel: hide,
  };
};

// The step one undo (dir < 0) or redo away, the cursor put back where it was.
export const peekStep = (h, dir) => {
  const m = h ? (dir < 0 ? h.undo() : h.redo()) : null;
  if (m == null) return null;
  if (dir < 0) h.redo(); else h.undo();
  return m;
};

// A line still being drawn is copied too: it stays on screen, and a turn or flip moves only the copy.
const ownLines = (app) => { app.lines = structuredClone(app.lines ?? []); app.currentLine = structuredClone(app.currentLine ?? null); };

// A history step as undo shows it (editing.js restoreHistoryStep), without its persistence.
const showStep = (app, step) => {
  if (!step || (app.isDrawing && app.currentLine) || !canEdit(app)) return null;
  const m = Array.isArray(step) ? { lines: step } : step;
  app.strokeFx?.cancel?.();
  Object.assign(app, noMarks());
  app.lines = m.lines;
  if (m.filter && !sameFilter(m, app)) {
    if (m.filterColor) app.settings.preview('filterColor', m.filterColor);
    app.settings.preview('imageFilter', m.filter);
  }
  const moved = !!app.imageModel?.restoreView?.(m);
  const refit = !!m.pageFit && m.pageFit !== app.pageFit && !!app.imageModel?.reframe?.(m.pageFit);
  if (moved || refit) app.zoomPan.fitToWindow();
  app.renderer.redraw();
  return moved || refit ? 'snap' : null;
};

// The previewers, one per kind of toolbar action.
export const PREVIEW = Object.freeze({
  turn: (dir) => (app) => {
    if (!app.originalImage || !canEdit(app)) return null;
    ownLines(app);
    app.imageModel.rotateImage(dir, { preview: true });
    return 'snap';
  },
  flip: () => (app) => {
    if (!app.originalImage || !canEdit(app)) return null;
    ownLines(app);
    app.imageModel.flipImage({ preview: true });
    return 'snap';
  },
  clearLines: () => (app) => {
    if (!canEdit(app)) return null;
    Object.assign(app, noMarks());
    app.lines = [];
    app.renderer.redraw();
    return null;
  },
  history: (dir) => (app) => showStep(app, peekStep(app.history, dir)),
  fit: () => (app) => {
    if (!app.image) return null;
    zoomToFit(app.zoomPan);
    return 'glide';
  },
  // `look`: the value every line takes, the toolbar's when left out.
  toolbarColor: (kind, look) => (app) => {
    if (!canFollowToolbarColor(app, kind, look ?? app)) return null;
    ownLines(app);
    followToolbarColor(app, kind, app.lines, look ?? app);
    app.renderer.redraw();
    return null;
  },
  // A Line style row: the toolbar shows it, and every line the project lets restyle wears it.
  toolbarStyle: (style) => (app) => {
    app.settings.preview('style', style, { shown: true });
    if (canFollowToolbarColor(app, 'style')) {
      ownLines(app);
      followToolbarColor(app, 'style');
    }
    app.renderer.redraw();
    return null;
  },
  // Line `idx` shown wearing one value of its own, as its swatch or number would set it.
  lineValue: (idx, prop, value) => (app) => {
    if (!app.lines?.[idx] || !canEdit(app)) return null;
    ownLines(app);
    applyLineChange(app, idx, prop, value, { commit: false });
    return null;
  },
  setting: (key, value) => (app) => {
    app.settings.preview(key, value);
    return null;
  },
});
