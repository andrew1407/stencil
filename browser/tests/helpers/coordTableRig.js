// The <tbody> CoordTable (js/ui/panel/coordTable.js) builds its rows into, for the panel suites that run update():
// appended rows land in `rows`, querySelectorAll lists them and querySelector finds a row by its `"<ptIdx>"`
// (anything else is null). `over` is spread last: a suite's own lookups or setters.
import { createStubElement } from './dom.js';

export const rowsBody = (over = {}) => {
  const body = createStubElement('tbody', {
    rows: [],
    appendChild(r) { body.rows.push(r); },
    querySelectorAll: () => body.rows,
    querySelector: (sel) => {
      const idx = /tr\[data-pt-idx="(\d+)"\]/.exec(sel)?.[1];
      return idx === undefined ? null : body.rows.find((r) => String(r.dataset.ptIdx) === idx) ?? null;
    },
    ...over,
  });
  return body;
};
