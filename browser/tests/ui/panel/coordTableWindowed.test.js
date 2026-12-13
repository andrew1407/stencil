// The points table past VIRTUAL_ROWS (js/ui/panel/coordTable.js over rowWindow.js): a line of more points than the
// threshold lists only the rows on screen, newest first, between spacers, with the sizing row last; a drag repaints
// those rows in place; a canvas pick far down the line scrolls its row into view; a click focuses the point its row
// names; and a Delete on a windowed row removes that point and focuses the one that slid into its place.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement } from '../../helpers/dom.js';
import { Emitter } from '../../../js/core/emitter.js';

const ROW_PX = 28;   // rowWindow's first guess: the rows below report no offsetTop, so it keeps it
const node = (tag) => {
  // A row's markup stays a string; the two px cells a repaint writes are stand-ins of their own.
  const cells = {};
  const el = createStubElement(tag, { focus() { focused.push(el); },
    querySelector: (sel) => (sel.startsWith('.cell-px-') ? (cells[sel] ??= createStubElement('td', { querySelector: () => null })) : null),
    querySelectorAll: () => [] });
  el.closest = (sel) => (/tr\[data-pt-idx\]/.test(sel) && el.dataset.ptIdx !== undefined ? el : null);
  return el;
};
let focused = [];
globalThis.document = {
  createElement: node,
  createDocumentFragment: () => node('#fragment'),
};
const { CoordTable } = await import('../../../js/ui/panel/coordTable.js');
const { VIRTUAL_ROWS } = await import('../../../js/ui/panel/rowWindow.js');

const table = (count) => {
  const listeners = {};
  const scroller = { scrollTop: 0, clientHeight: 280, addEventListener() {}, getBoundingClientRect: () => ({ top: 100 }),
    scrollTo({ top }) { scroller.scrollTop = top; } };
  const body = createStubElement('tbody', {
    parentElement: { tHead: { offsetHeight: 0 } },
    closest: (sel) => (sel === '#coord-body' ? scroller : null),
    getBoundingClientRect: () => ({ top: 100 - scroller.scrollTop }),
    addEventListener: (type, fn) => { listeners[type] = fn; },
    replaceChildren(frag) { body.children = [...frag.children]; },
    querySelector(sel) {
      if (sel === 'input') return null;
      const i = /"(\d+)"/.exec(sel)?.[1];
      return body.children.find((r) => String(r.dataset.ptIdx) === i) ?? null;
    },
    querySelectorAll: () => body.children.filter((r) => r.dataset.ptIdx !== undefined),
  });
  const changes = new Emitter();
  const app = {
    lines: [{ points: Array.from({ length: count }, (_, i) => ({ x: i, y: 2 * i })) }], currentLine: null,
    selectedLineIdx: -1, coordLineIdx: 0, focusedPtIdx: -1, hoveredPtIdx: -1, unit: 'cm', pageSize: 'A4',
    canvas: { width: 1000, height: 1000 }, coordinatesBody: body, history: 0, changes,
    renderer: { redraw() {} }, compareReadOnly: () => false, saveHistory() { app.history += 1; },
  };
  app.coordTable = new CoordTable(app);
  app.coordTable.update(app.lines[0].points, 0);
  const rows = () => body.querySelectorAll();
  const listed = () => rows().map((r) => Number(r.dataset.ptIdx));
  const fire = (type, row, more = {}) => listeners[type]({ target: row, preventDefault() {}, stopPropagation() {}, ...more });
  return { app, body, scroller, rows, listed, fire };
};

test('a line of VIRTUAL_ROWS points lists every row; one more lists the rows on screen, newest first, the sizer last', () => {
  assert.equal(table(VIRTUAL_ROWS).listed().length, VIRTUAL_ROWS);
  const { body, listed } = table(VIRTUAL_ROWS + 1);
  const shown = listed();
  assert.ok(shown.length < 60, `${shown.length} rows listed, not ${VIRTUAL_ROWS + 1}`);
  assert.deepEqual(shown.slice(0, 3), [VIRTUAL_ROWS, VIRTUAL_ROWS - 1, VIRTUAL_ROWS - 2], 'the newest point on top');
  const spacer = body.children.find((r) => r.className === 'row-window-spacer');
  assert.equal(spacer.children[0].style.cssText, `height:${(VIRTUAL_ROWS + 1 - shown.length) * ROW_PX}px;padding:0;border:0;`);
  assert.equal(body.children.at(-1).style.visibility, 'collapse', 'the unseen sizing row closes the body');
});

test('a drag repaints the listed rows in place: the same nodes, the moved point\'s new cells', () => {
  const { app, rows } = table(VIRTUAL_ROWS + 50);
  const before = rows();
  const top = before[0];
  const idx = Number(top.dataset.ptIdx);
  app.lines[0].points[idx] = { x: 777, y: 888 };
  app.coordTable.refreshRows(app.lines[0].points, 0);
  assert.deepEqual(rows(), before, 'no row rebuilt');
  assert.deepEqual([top.querySelector('.cell-px-x').textContent, top.querySelector('.cell-px-y').textContent], [777, 888],
    'its cells show the moved point');
});

test('a canvas pick far down the line scrolls its row into view and lists it', () => {
  const { app, scroller, listed } = table(VIRTUAL_ROWS + 300);
  app.coordTable.revealRow(3);
  assert.ok(scroller.scrollTop > 0, 'scrolled down to the oldest points');
  app.coordTable.update();   // the smooth scroll has landed: a listing renders the rows where it stands
  assert.ok(listed().includes(3), `row 3 listed, got ${listed().slice(0, 3)}…`);
});

test('a click focuses the point its row names; a Delete removes that point and focuses the next older', () => {
  const { app, rows, fire } = table(VIRTUAL_ROWS + 10);
  const row = rows()[2];
  const idx = Number(row.dataset.ptIdx);
  fire('click', row);
  assert.equal(app.focusedPtIdx, idx);
  const doomed = app.lines[0].points[idx];
  focused = [];
  fire('keydown', row, { key: 'Delete' });
  assert.equal(app.lines[0].points.length, VIRTUAL_ROWS + 9);
  assert.ok(!app.lines[0].points.includes(doomed), 'that very point is gone');
  assert.equal(String(focused.at(-1)?.dataset.ptIdx), String(idx - 1), 'the next older point\'s row takes the focus');
});
