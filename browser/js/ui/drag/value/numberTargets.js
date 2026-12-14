// The thickness and point-size numbers a value drag lifts and lands on: the toolbar's two fields
// (the size a new line takes), the selected-line bar's and each Lines-table row's cells (that
// line's own). A number is clamped to the range of the target it lands on, whichever kind it was.
// Desktop twin: desktop/src/app/selection/linesTableParts.hpp and the style toolbar.
import { createDragPreview, PREVIEW } from '../../../core/app/dragPreview.js';
import { canEdit } from '../../../core/app/viewerLock.js';
import { applyLineChange } from '../../../core/line/selection.js';
import { clampThickness, clampPointSize } from '../../../core/settings/limits.js';
import { keptTarget, laidOut } from './session.js';

export const TOOLBAR_NUMBERS = Object.freeze({ 'line-thickness': 'thickness', 'point-size': 'pointSize' });
export const SELECTION_NUMBERS = Object.freeze({
  'sel-thickness': 'thickness', 'sel-point-size': 'pointSize', 'fs-sel-thickness': 'thickness', 'fs-sel-point-size': 'pointSize',
});
const CLAMP = Object.freeze({ thickness: clampThickness, pointSize: clampPointSize });
const ROW_CELL = '.lines-row .lines-num';

const fieldNumber = (el) => (String(el.value ?? '').trim() === '' ? NaN : Number(el.value));
// A line drawn before it had a point size of its own draws at the toolbar's.
const lineValue = (app, idx, prop) => (prop === 'pointSize' ? app.lines[idx]?.pointSize ?? app.pointSize : app.lines[idx]?.[prop]);
const rowIndex = (cell) => parseInt(cell.closest?.('.lines-row')?.dataset.idx, 10);

/** The number `node` lifts — `{ el, prop, read() }` — or null. A cell with its editor open lifts none. */
export const numberSourceOf = (app, node) => {
  const id = node?.id;
  const prop = TOOLBAR_NUMBERS[id] ?? SELECTION_NUMBERS[id];
  if (prop) return { el: node, prop, read: () => fieldNumber(node) };
  const cell = node?.closest?.('.lines-num');
  if (!cell?.closest?.('.lines-row') || !CLAMP[cell.dataset.prop] || cell.querySelector?.('input')) return null;
  return { el: cell, prop: cell.dataset.prop, read: () => Number(lineValue(app, rowIndex(cell), cell.dataset.prop)) };
};

// The field shows `v` while hovered; a drop types it there, its own change committing it.
const fieldTarget = (el, v, preview = null) => ({
  el, preview,
  face: () => {
    const was = el.value;
    el.value = String(v);
    return () => { el.value = was; };
  },
  apply: () => {
    el.value = String(v);
    el.dispatchEvent(new Event('change', { bubbles: true }));
  },
});

const fields = (app, ids, { source, n }, doc, line = false) => Object.entries(ids).flatMap(([id, prop]) => {
  const el = doc.getElementById(id);
  const v = CLAMP[prop](n);
  if (!el || el === source || el.disabled || !laidOut(el)) return [];
  if (fieldNumber(el) === v) return [keptTarget(el)];
  return [fieldTarget(el, v, line ? createDragPreview(app, PREVIEW.lineValue(app.selectedLineIdx, prop, v)) : null)];
});

const rowCells = (app, { source, n }, doc) => [...doc.querySelectorAll(ROW_CELL)].flatMap((el) => {
  const idx = rowIndex(el);
  const prop = el.dataset.prop;
  const v = CLAMP[prop]?.(n);
  if (el === source || v === undefined || !app.lines[idx] || !laidOut(el)) return [];
  if (Number(lineValue(app, idx, prop)) === v) return [keptTarget(el)];
  return [{
    el,
    preview: createDragPreview(app, PREVIEW.lineValue(idx, prop, v)),
    face: () => {
      const was = el.textContent;
      el.textContent = String(v);
      return () => { el.textContent = was; };
    },
    apply: () => {
      if (applyLineChange(app, idx, prop, v) && idx === app.selectedLineIdx) app.showSelectionPanel(app.lines[idx]);
    },
  }];
});

/** The number targets lit for `drag` = `{ source, n }`: every field and cell that can take it. */
export const numberTargets = (app, drag, doc = document) => {
  const lines = canEdit(app);
  return [
    ...fields(app, TOOLBAR_NUMBERS, drag, doc),
    ...(lines && app.selectedLineIdx >= 0 ? fields(app, SELECTION_NUMBERS, drag, doc, true) : []),
    ...(lines ? rowCells(app, drag, doc) : []),
  ];
};
