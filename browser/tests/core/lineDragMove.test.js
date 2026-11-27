// The whole-line move (dragMove, js/core/touch/dragGestures.js): a LINE drag translates ALL points by the
// drag delta whatever the live Shift state, while a SEGMENT drag keeps its Shift upgrade (held → whole line),
// each switch re-based on the line as it stands.
// The gesture naturally ends with Shift released a beat before the button, so reading `shiftKey` then snapped
// every point but the grabbed segment's endpoints back to the snapshot.

import { test } from 'node:test';
import assert from 'node:assert/strict';
import { dragMove, beginSegmentDrag } from '../../js/core/touch/dragGestures.js';

// Stand-in with just the collaborators dragMove touches (the removeSelectedLines.test.js
// approach): a plain object, no DOM; its canvas sits at the origin at 1:1, so client px are image px.
const makeApp = (lines) => {
  const app = {
    lines,
    coordLineIdx: -1,
    scale: 1,
    isDraggingSegment: false,
    draggingSegment: null,
    isDraggingLine: false,
    draggingLine: null,
    redraws: 0,
    canvas: { width: 100, height: 100, style: {}, getBoundingClientRect: () => ({ left: 0, top: 0, width: 100, height: 100 }) },
    renderer: { redraw() { app.redraws++; }, requestRedraw() { app.redraws++; } },
    coordTable: { update() {}, refreshRows() {}, refreshCoordRow() {} },
  };
  return app;
};

const snapshot = (line) => line.points.map(p => ({ x: p.x, y: p.y }));

test('a line drag translates EVERY point, even with Shift released', () => {
  const line = { points: [{ x: 0, y: 0 }, { x: 10, y: 0 }, { x: 20, y: 5 }, { x: 30, y: 9 }] };
  const app = makeApp([line]);
  app.isDraggingLine = true;
  app.draggingLine = { lineIdx: 0, startX: 0, startY: 0, origPoints: snapshot(line), multiOrig: null };

  dragMove(app, 7, 3, /*shiftKey=*/false);   // Shift already up — the buggy path
  assert.deepEqual(line.points, [
    { x: 7, y: 3 }, { x: 17, y: 3 }, { x: 27, y: 8 }, { x: 37, y: 12 },
  ], 'all points (including the LAST) carry the full drag delta');

  // Shift held must be identical; the cursor above the picture reads its top edge (canvasCoords).
  dragMove(app, 2, -1, /*shiftKey=*/true);
  assert.deepEqual(line.points, [
    { x: 2, y: 0 }, { x: 12, y: 0 }, { x: 22, y: 5 }, { x: 32, y: 9 },
  ], 'deltas derive from the snapshot — toggling Shift never accumulates');
});

test('a multi-select line drag translates every selected line fully', () => {
  const a = { points: [{ x: 0, y: 0 }, { x: 4, y: 4 }] };
  const b = { points: [{ x: 10, y: 10 }, { x: 14, y: 10 }, { x: 18, y: 12 }] };
  const app = makeApp([a, b]);
  app.isDraggingLine = true;
  app.draggingLine = {
    lineIdx: 0, startX: 0, startY: 0, origPoints: snapshot(a),
    multiOrig: [{ li: 0, pts: snapshot(a) }, { li: 1, pts: snapshot(b) }],
  };

  dragMove(app, 5, 5, false);
  assert.deepEqual(a.points, [{ x: 5, y: 5 }, { x: 9, y: 9 }]);
  assert.deepEqual(b.points, [{ x: 15, y: 15 }, { x: 19, y: 15 }, { x: 23, y: 17 }],
    'the second selected line moves whole too — no partial iteration');
});

test('a segment drag upgrades to the whole line while Shift is held, each switch carrying on from where it is', () => {
  const line = { points: [{ x: 0, y: 0 }, { x: 10, y: 0 }, { x: 20, y: 0 }] };
  const app = makeApp([line]);
  beginSegmentDrag(app, { lineIdx: 0, ptIdx1: 0, ptIdx2: 1 }, 0, 0);

  dragMove(app, 3, 2, false);
  assert.deepEqual(line.points, [{ x: 3, y: 2 }, { x: 13, y: 2 }, { x: 20, y: 0 }],
    'without Shift only the grabbed segment endpoints move');

  const rows = [];
  app.coordLineIdx = 0;
  app.coordTable.refreshRows = (pts) => rows.push(pts.length);
  dragMove(app, 5, 2, true);
  assert.deepEqual(line.points, [{ x: 5, y: 2 }, { x: 15, y: 2 }, { x: 22, y: 0 }],
    'with Shift the line moves as it stands, the segment already moved going along (user report)');
  assert.deepEqual(rows, [3], '…and its coordinate rows say so');

  dragMove(app, 6, 3, false);
  assert.deepEqual(line.points, [{ x: 6, y: 3 }, { x: 16, y: 3 }, { x: 22, y: 0 }],
    'Shift released: the segment carries on, the rest stays where the line was moved to');
});

test('a segment move without Shift writes the grabbed endpoints only, not every point', () => {
  const writes = { n: 0 };
  const point = (x, y) => {
    let px = x, py = y;
    return { get x() { return px; }, set x(v) { writes.n++; px = v; }, get y() { return py; }, set y(v) { writes.n++; py = v; } };
  };
  const line = { points: Array.from({ length: 500 }, (_, i) => point(i, 0)) };
  const app = makeApp([line]);
  app.isDraggingSegment = true;
  app.draggingSegment = {
    lineIdx: 0, ptIdx1: 10, ptIdx2: 11, startX: 0, startY: 0,
    origPt1: { x: 10, y: 0 }, origPt2: { x: 11, y: 0 },
    origPoints: line.points.map((p) => ({ x: p.x, y: p.y })), shifted: false,
  };
  dragMove(app, 3, 2, false);
  assert.equal(writes.n, 4);
});
