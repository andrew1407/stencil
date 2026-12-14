// A Line style row dragged out of the open list onto the canvas (js/ui/drag/listItemDrag.js styleRowDrop
// over js/core/line/toolbarColor.js): over the canvas every line and the toolbar show the style, leaving
// puts back exactly what was there, a drop picks the row as a click does and restyles every line as one
// step (none when no line needs it), and a drop elsewhere or Escape changes nothing, the list still open.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, installDom } from '../../helpers/dom.js';
import { HistoryStack } from '../../../js/core/historyStack.js';

const element = (tag) => {
  const memo = new Map();
  const node = createStubElement(tag, {
    querySelector: (sel) => memo.get(sel) ?? memo.set(sel, node.appendChild(element('span'))).get(sel),
    click: () => node.dispatch('click', { preventDefault() {} }),
    querySelectorAll: (sel) => (sel === '.accent-dd-opt' ? node.children.filter((c) => c.classList.contains('accent-dd-opt')) : []),
  });
  return node;
};
installDom({ createElement: element }, {
  window: { innerWidth: 1200, innerHeight: 800, addEventListener() {}, removeEventListener() {} },
  HTMLSelectElement: class { get value() { return this._value; } set value(v) { this._value = v; } },
});
const { enhanceSelect } = await import('../../../js/ui/control/customSelect.js');
const { createIconDrag } = await import('../../../js/ui/drag/iconDrag.js');
const { canvasDropHooks } = await import('../../../js/ui/drag/canvasDrop.js');
const { styleRowDrop, listDragOut, STYLE_SELECT } = await import('../../../js/ui/drag/listItemDrag.js');

const pts = [{ x: 1, y: 1 }, { x: 5, y: 5 }];
const ln = (style) => ({ points: structuredClone(pts), color: '#ff0000', thickness: 2, ...(style ? { style } : {}) });

const rig = (lines, { readOnly = false } = {}) => {
  const vp = createStubElement('div');
  const page = createStubElement('div');
  const history = new HistoryStack();
  const shown = [];   // the toolbar face's values, in order
  const app = {
    lines, style: 'solid', history, redraws: 0, selectedLineIdx: -1, selectedLines: [], currentLine: null,
    canvas: { closest: () => vp }, compareReadOnly: () => readOnly, changes: { emit() {} },
    saveHistory: () => history.push({ lines: structuredClone(app.lines) }), showSelectionPanel() {},
    settings: {
      preview: (k, v, { shown: face = false } = {}) => { app[k] = v; if (face) shown.push(v); },
      setLineStyle: (v) => { app.style = v; shown.push(v); },
    },
    renderer: { redraw: () => { app.redraws += 1; } }, zoomPan: { viewAnchor: () => null },
  };
  const host = element('div');
  const select = host.appendChild(element('select'));
  Object.assign(select, { id: STYLE_SELECT, _value: 'solid',
    options: ['solid', 'dashed', 'dotted'].map((v) => ({ value: v, textContent: v })) });
  select.dispatchEvent = () => app.settings.setLineStyle(select._value);
  const rows = new Map();
  enhanceSelect(select, { dragOut: (li, v, st) => rows.set(v, { li, st }) });
  const [trigger, menu] = select.parentNode.children.slice(-2);
  trigger.dispatch('click', { preventDefault() {} });
  const { li, st } = rows.get('dashed');
  const m = createIconDrag({
    ...canvasDropHooks(styleRowDrop(app, li, 'dashed', { calm: () => st.restorePreview() })),
    originRect: () => ({ left: 0, top: 0, right: 40, bottom: 20 }),
    targetAt: (x) => (x >= 400 ? vp : page),
  });
  return { app, m, menu, shown, select };
};
const styles = (app) => app.lines.map((l) => l.style ?? '');

test('only the Line style select takes the style drag', () => {
  assert.equal(typeof listDragOut({}, { id: STYLE_SELECT }), 'function');
  assert.equal(listDragOut({}, { id: 'point-size' }), null);
});

test('over the canvas every line and the toolbar show the row, leaving puts back exactly what was there', () => {
  const lines = [ln(''), ln('dotted')];
  const { app, m, menu, shown } = rig(lines);
  const before = JSON.stringify(lines);
  m.press(10, 10);
  m.move(500, 300);
  assert.deepEqual(styles(app), ['dashed', 'dashed']);
  assert.equal(app.style, 'dashed');
  assert.deepEqual(shown, ['dashed'], 'the toolbar shows the row');
  assert.equal(JSON.stringify(lines), before, 'the preview restyles a copy');
  assert.equal(menu.hidden, false, 'the list stays open during the drag');
  m.move(200, 300);
  assert.equal(app.lines, lines);
  assert.equal(JSON.stringify(app.lines), before);
  assert.equal(app.style, 'solid');
  assert.deepEqual(shown, ['dashed', 'solid'], 'and the toolbar its own value again');
  m.release(200, 300);
  assert.equal(app.history.history.length, 0);
  assert.equal(menu.hidden, false, 'a drop elsewhere leaves the list open');
});

test('dropped on the canvas: picked as a click, every line restyled in one step, the list closed', () => {
  const { app, m, menu, select } = rig([ln(''), ln('dotted'), ln('dashed')]);
  m.press(10, 10);
  m.move(500, 300);
  m.release(500, 300);
  assert.equal(app.style, 'dashed');
  assert.equal(select.value, 'dashed');
  assert.deepEqual(styles(app), ['dashed', 'dashed', 'dashed']);
  assert.equal(app.history.history.length, 1, 'one undo step');
  assert.equal(menu.hidden, true);
});

test('dropped when every line already wears it: only the pick, no empty step', () => {
  const { app, m, menu } = rig([ln('dashed'), ln('dashed')]);
  m.press(10, 10);
  m.move(500, 300);
  m.release(500, 300);
  assert.equal(app.style, 'dashed');
  assert.equal(app.history.history.length, 0);
  assert.equal(menu.hidden, true);
});

test('a read-only comparison previews and picks the style but restyles no line', () => {
  const { app, m } = rig([ln(''), ln('dotted')], { readOnly: true });
  m.press(10, 10);
  m.move(500, 300);
  assert.deepEqual(styles(app), ['', 'dotted']);
  m.release(500, 300);
  assert.equal(app.style, 'dashed');
  assert.deepEqual(styles(app), ['', 'dotted']);
  assert.equal(app.history.history.length, 0);
});

test('Escape or a return to the list applies nothing, history untouched, the list open', () => {
  const { app, m, menu } = rig([ln(''), ln('dotted')]);
  const before = JSON.stringify(app.lines);
  for (const end of [() => m.abort(), () => m.release(5, 5)]) {
    m.press(10, 10);
    m.move(500, 300);
    end();
    assert.equal(JSON.stringify(app.lines), before);
    assert.equal(app.style, 'solid');
    assert.equal(app.history.history.length, 0);
    assert.equal(menu.hidden, false);
  }
});
