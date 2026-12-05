// Ctrl/⌘+click away from every segment, while not drawing, adds a point: a new one-point line,
// or — with a line selected — a point connected to it (shapeBuilder.addConnectedPoint).
import test from 'node:test';
import assert from 'node:assert/strict';
import { canvasCoords } from '../../../js/core/pointer/canvasCoords.js';

import { canvasClick } from '../../../js/core/pointer/canvasClick.js';

const stubApp = (over = {}) => ({
  lines: [], currentLine: null, selectedLineIdx: -1, coordLineIdx: -1, focusedPtIdx: -1,
  isDrawing: false, drawMode: 'line', image: {}, color: '#f00', thickness: 2, pointSize: 4,
  style: 'solid', strokeFx: { flyIn() {} }, coordTable: { update() {} }, renderer: { redraw() {} },
  showSelectionPanel() {}, saveHistory() {},
  compareReadOnly: () => false,
  // Client px are image px: the canvas sits at the origin at 1:1 (pointer/canvasCoords.js).
  canvas: { width: 100, height: 100, style: {}, getBoundingClientRect: () => ({ left: 0, top: 0, width: 100, height: 100 }) },
  findNearestSegmentWithIdx: () => null,
  ...over,
});

for (const [name, mod] of [['Ctrl', { ctrlKey: true }], ['⌘', { metaKey: true }]]) {
  test(`${name}+click on empty canvas starts a one-point line and selects it`, () => {
    const app = stubApp();
    assert.doesNotThrow(() => canvasClick(app, { clientX: 30, clientY: 40, ...mod }));
    assert.equal(app.lines.length, 1);
    assert.deepEqual(app.lines[0].points, [{ x: 30, y: 40 }]);
    assert.equal(app.selectedLineIdx, 0);
  });
}

test('Ctrl+click with a line selected connects the point to that line', () => {
  const app = stubApp({ lines: [{ points: [{ x: 0, y: 0 }, { x: 10, y: 0 }] }], selectedLineIdx: 0 });
  canvasClick(app, { clientX: 20, clientY: 5, ctrlKey: true });
  assert.equal(app.lines.length, 1);
  assert.deepEqual(app.lines[0].points.at(-1), { x: 20, y: 5 });
});

// A press just outside the picture (core/pointer/canvasCoords.js) lands on its edge: image px stay
// inside [0, width] × [0, height].
const app = () => ({
  scale: 1,
  canvas: { width: 400, height: 300, style: {}, getBoundingClientRect: () => ({ left: 10, top: 20, width: 200, height: 150 }) },
});

test('inside the picture the mapping is the plain css → image scale', () => {
  const { x, y, cssX, cssY } = canvasCoords(app(), 60, 70);
  assert.deepEqual([x, y, cssX, cssY], [100, 100, 50, 50]);
});

test('past any edge the image px clamp to it; the css px do not', () => {
  const low = canvasCoords(app(), 9.5, 19);
  assert.deepEqual([low.x, low.y], [0, 0]);
  assert.deepEqual([low.cssX, low.cssY], [-0.5, -1], 'the zoom rect and divider still read the raw offset');
  const high = canvasCoords(app(), 300, 400);
  assert.deepEqual([high.x, high.y], [400, 300]);
});
