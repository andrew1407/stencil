// The toolbar's line or point swatch dragged onto the canvas (js/ui/drag/colorDrag.js over
// js/core/line/restyle.js): the canvas is lit while a line can take the toolbar colour, even
// when every line wears it already; hovering previews every line following, leaving puts back what was
// there, a drop applies once as one history step, and a drop of a worn colour, elsewhere or a cancel changes nothing.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installMenuDom } from '../../helpers/menuDom.js';
import { createStubElement } from '../../helpers/dom.js';
import { colorDragHooks } from '../../../js/ui/drag/colorDrag.js';
import { restyleDrop } from '../../../js/ui/drag/canvasDrop.js';
import { createIconDrag, TARGET_CLASS } from '../../../js/ui/drag/iconDrag.js';
import { linesStray, restyleLines } from '../../../js/core/line/restyle.js';
import { HistoryStack } from '../../../js/core/historyStack.js';

const pts = [{ x: 1, y: 1 }, { x: 5, y: 5 }];
const ln = (color, pointColor) => ({ points: structuredClone(pts), color, pointColor, thickness: 2 });
const fakeApp = (lines, { color = '#ff0000', pointColor = '#00ff00', readOnly = false } = {}) => {
  const vp = createStubElement('div');
  const history = new HistoryStack();
  const app = {
    lines, color, pointColor, history, vp, redraws: 0, selectedLineIdx: -1, selectedLines: [], currentLine: null,
    canvas: { closest: () => vp }, compareReadOnly: () => readOnly,
    saveHistory: () => history.push({ lines: structuredClone(app.lines) }),
    showSelectionPanel() {}, settings: { preview: (k, v) => { app[k] = v; } },
    renderer: { redraw: () => { app.redraws += 1; } }, zoomPan: { viewAnchor: () => null },
  };
  return app;
};

const rig = (t, app, kind) => {
  const doc = installMenuDom();
  doc.body.innerHTML = `<input type="color" id="${kind === 'color' ? 'line-color' : 'point-color'}" value="#123456">`;
  t.after(() => doc.restore());
  const page = createStubElement('div');
  const chip = { move() {}, destroy() { chip.gone = true; } };
  const m = createIconDrag({
    ...colorDragHooks(doc.body.children[0], { chipFor: () => chip, targets: () => [], canvas: restyleDrop(app, kind) }),
    originRect: () => ({ left: 0, top: 0, right: 20, bottom: 20 }),
    targetAt: (x) => (x >= 400 ? app.vp : page),
  });
  return { m, chip, lit: () => app.vp.classList.contains(TARGET_CLASS) };
};
const snap = (app) => JSON.stringify(app.lines);

// [why, kind, lines, toolbar, lit, a drop changes the lines]
const LIT = [
  ['every line wears the line colour', 'color', [ln('#ff0000', ''), ln('#FF0000', '#00ff00')], {}, true, false],
  ['one line has its own colour', 'color', [ln('#ff0000', ''), ln('#0000ff', '')], {}, true, true],
  ['every line\'s points wear the point colour', 'pointColor', [ln('#ff0000', '#00ff00'), ln('#0000ff', '#00ff00')], {}, true, false],
  ['a line on \'\' paints its points in its own colour', 'pointColor', [ln('#ff0000', ''), ln('#0000ff', '#00ff00')], {}, true, true],
  ['\'\' toolbar point colour: pinned points that equal the line follow', 'pointColor', [ln('#ff0000', '#ff0000'), ln('#0000ff', '')], { pointColor: '' }, true, false],
  ['\'\' toolbar point colour: a pin of another colour strays', 'pointColor', [ln('#ff0000', '#00ff00')], { pointColor: '' }, true, true],
  ['a read-only comparison lights nothing', 'color', [ln('#0000ff', '')], { readOnly: true }, false, false],
];
for (const [why, kind, lines, toolbar, lit, changes] of LIT) {
  test(`${why}: canvas ${lit ? 'lit' : 'not lit'}${lit && !changes ? ', a drop changes nothing' : ''}`, (t) => {
    const app = fakeApp(lines, toolbar);
    const r = rig(t, app, kind);
    const before = snap(app);
    r.m.press(5, 5);
    r.m.move(100, 100);
    assert.equal(r.lit(), lit);
    r.m.move(500, 300);
    if (!changes) assert.equal(snap(app), before, 'the hover preview shows no change');
    r.m.release(500, 300);
    assert.equal(app.history.history.length, changes ? 1 : 0, changes ? 'one step' : 'a drop does nothing');
    if (!changes) assert.equal(snap(app), before);
  });
}

test('hovering previews every line on its colour, leaving puts back exactly what was there', (t) => {
  const app = fakeApp([ln('#ff0000', ''), ln('#0000ff', '')]);
  const lines = app.lines;
  const before = snap(app);
  const r = rig(t, app, 'color');
  r.m.press(5, 5);
  r.m.move(500, 300);
  assert.deepEqual(app.lines.map((l) => [l.color, l.pointColor]), [['#ff0000', '#ff0000'], ['#ff0000', '#0000ff']]);
  assert.equal(snap({ lines }), before, 'the preview paints a copy');
  r.m.move(200, 300);
  assert.equal(app.lines, lines);
  assert.equal(snap(app), before);
  r.m.move(500, 300);
  r.m.release(200, 300);
  assert.equal(snap(app), before, 'released elsewhere: nothing applied');
  assert.equal(app.history.history.length, 0);
  assert.equal(r.lit(), false);
});

test('dropped on the canvas: the line colour lands once, a line on \'\' pinning its points first', (t) => {
  const app = fakeApp([ln('#ff0000', ''), ln('#0000ff', ''), ln('#0000ff', '#abcdef')]);
  const r = rig(t, app, 'color');
  r.m.press(5, 5);
  r.m.move(500, 300);
  r.m.release(500, 300);
  assert.deepEqual(app.lines.map((l) => [l.color, l.pointColor]),
    [['#ff0000', '#ff0000'], ['#ff0000', '#0000ff'], ['#ff0000', '#abcdef']]);
  assert.equal(app.history.history.length, 1);
  assert.equal(linesStray(app, 'color'), false);
  assert.equal(r.chip.gone, true);
});

test('dropped on the canvas: the point colour lands on every line, \'\' staying \'\'', (t) => {
  for (const pointColor of ['#00ff00', '']) {
    const app = fakeApp([ln('#ff0000', '#abcdef'), ln('#0000ff', '')], { pointColor });
    const r = rig(t, app, 'pointColor');
    r.m.press(5, 5);
    r.m.move(500, 300);
    r.m.release(500, 300);
    assert.deepEqual(app.lines.map((l) => l.pointColor), [pointColor, pointColor]);
    assert.deepEqual(app.lines.map((l) => l.color), ['#ff0000', '#0000ff'], 'the strokes stay');
    assert.equal(app.history.history.length, 1);
  }
});

test('Escape or a return to the swatch applies nothing and leaves history alone', (t) => {
  const app = fakeApp([ln('#0000ff', '')]);
  const before = snap(app);
  const r = rig(t, app, 'color');
  for (const end of [() => r.m.abort(), () => r.m.release(5, 5)]) {
    r.m.press(5, 5);
    r.m.move(500, 300);
    assert.notEqual(snap(app), before);
    end();
    assert.equal(snap(app), before);
    assert.equal(app.history.history.length, 0);
    assert.equal(r.lit(), false);
  }
});

test('restyleLines records nothing when every line already follows', () => {
  const app = fakeApp([ln('#ff0000', '')]);
  assert.equal(restyleLines(app, 'color'), false);
  assert.equal(app.history.history.length, 0);
});
