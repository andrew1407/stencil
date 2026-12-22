// An edit the viewer lock overtook mid-gesture (pair contract §6b): the drag, the band or the stroke in
// flight ends without committing, and the lines go back to the undo step on screen.
import { activeGesture } from './gesture.js';
import { CHANGE, changed } from '../app/changes.js';
import { dropCommits } from '../app/pendingCommit.js';

const EDITS = Object.freeze(['point', 'segment', 'line', 'rectDraw']);

// True when an edit was in flight.
export const abandonEdit = (app) => {
  const dragging = EDITS.includes(activeGesture(app));
  if (!dragging && !app.isDrawing) return false;
  if (dragging) {
    app.isDraggingPoint = app.isDraggingSegment = app.isDraggingLine = app.isRectDrawDragging = false;
    app.draggingPoint = app.draggingSegment = app.draggingLine = app.rectDrawStart = app.rectDrawEnd = null;
    app.zoomPan?.hideZoomRectOverlay?.();
  }
  app.isDrawing = false;
  app.currentLine = null;
  app.continueLineIdx = app.continueInsertIdx = -1;
  app.undonePoints = [];
  dropCommits(app);
  const h = app.history;
  // Undo then redo hands back a fresh copy of the step on screen, which a drag mutated in place.
  if (h.historyStep >= 0) { h.undo(); app.restoreHistoryStep(h.redo()); }
  app.renderer.redraw();
  changed(app, CHANGE.drawing, CHANGE.lines);
  return true;
};

// The Shift+drag zoom band let go unframed; true when one was in flight.
export const cancelZoomRect = (app) => {
  if (activeGesture(app) !== 'zoomRect') return false;
  app.isZoomRectDragging = false;
  app.zoomRectStart = app.zoomRectEnd = null;
  app.zoomPan?.hideZoomRectOverlay?.();
  return true;
};
