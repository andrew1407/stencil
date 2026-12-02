// The table shape of a RowWindow (rowWindow.js): striped <tr> rows under a sticky header inside the
// panel's #coord-body scroller, a spacer being one empty cell across every column. Used by the points
// table (coordTable.js) and the lines list (lines/list.js).
import { RowWindow } from './rowWindow.js';

const tableShape = (columns) => Object.freeze({
  tag: 'tr',
  stripes: true,
  scroller: (body) => body.closest?.('#coord-body'),
  headPx: (body) => body.parentElement?.tHead?.offsetHeight ?? 0,
  spacer: (px) => {
    const row = document.createElement('tr');
    const cell = document.createElement('td');
    cell.colSpan = columns;
    cell.style.cssText = `height:${px}px;padding:0;border:0;`;
    row.appendChild(cell);
    return row;
  },
});

// Both lists run newest first (user request): position p shows item n - 1 - p, the first one added at the bottom.
export const newestAt = (n, p) => n - 1 - p;
// The item that slid into removed item i's place among the `n` left: the next older one, or the oldest.
export const olderAt = (n, i) => Math.min(Math.max(0, i - 1), n - 1);

// Puts `nodes` in `body` in order, a node already in its place left there (a focused row, an open cell editor),
// and drops whatever follows them.
export const placeRows = (body, nodes) => {
  nodes.forEach((node, p) => {
    const at = body.children[p];
    if (at !== node) body.insertBefore(node, at ?? null);
  });
  while (body.children.length > nodes.length) body.removeChild(body.children[body.children.length - 1]);
};

export const makeTableWindow = (body, { columns, ...opts }) => new RowWindow(body, { ...opts, shape: tableShape(columns) });
