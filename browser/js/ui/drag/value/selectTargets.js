// The selectors a selector value (a list row, or a closed selector's own value) lands on: a line style on
// the toolbar's Line style (the style a new line takes, no undo step) or the selected-line bar's Style, docked
// or fullscreen (that line, one step); a filter or compare mode on its toolbar selector. On the canvas a style
// restyles every line, a filter or mode repaints the picture. Desktop twin: desktop/src/support/menu/SearchCombo.cpp.
import { createDragPreview, PREVIEW } from '../../../core/app/dragPreview.js';
import { canEdit } from '../../../core/app/viewerLock.js';
import { canvasDropHooks, canvasFrame, toolbarLookDrop } from '../canvasDrop.js';
import { keptTarget, laidOut } from './session.js';

/** Each value selector's id and the kind of value it holds. */
export const SELECT_KINDS = Object.freeze({
  'line-style': 'style', 'sel-style': 'style', 'fs-sel-style': 'style', 'image-filter': 'imageFilter', 'compare-mode': 'compareMode',
});
// The bar's selectors: their value is the selected line's own.
const LINE_SELECTS = new Set(['sel-style', 'fs-sel-style']);

export const selectKindOf = (sel) => SELECT_KINDS[sel?.id] ?? null;
/** What a selector drag lights and hit-tests: an enhanced select's trigger, else the select itself. */
export const selectFace = (sel) => (sel?.dataset?.csEnhanced ? sel.parentNode?.querySelector?.('.accent-dd-trigger') ?? null : sel ?? null);
/** The label `sel` shows for `value`. */
export const optionLabel = (sel, value) => [...(sel?.options ?? [])].find((o) => o.value === value)?.textContent ?? String(value);

const setAndChange = (sel, v) => {
  if (sel.value === v) return;
  sel.value = v;
  sel.dispatchEvent(new Event('change', { bubbles: true }));
};

const target = (sel, face, v, { preview = null, pick = null } = {}) => ({
  el: face, preview,
  face: () => {
    const was = sel.value;
    sel.value = v;
    return () => { sel.value = was; };
  },
  apply: () => (pick ? pick() : setAndChange(sel, v)),
});

/** The selector targets lit for `drag` = `{ kind, v, source?, own?, pick? }`: every selector of that kind that
 *  can take it, bar a lifted `source` face; the row's `own` select takes the row's `pick` instead. */
export const selectTargets = (app, { kind, v, source = null, own = null, pick = null }, doc = document) =>
  Object.entries(SELECT_KINDS).flatMap(([id, k]) => {
    const sel = k === kind ? doc.getElementById(id) : null;
    const face = selectFace(sel);
    if (!sel || face === source || sel.disabled || !laidOut(face)) return [];
    const idx = app.selectedLineIdx;
    if (kind === 'style' && LINE_SELECTS.has(id) && (!(idx >= 0) || !app.lines?.[idx] || !canEdit(app))) return [];
    if (sel.value === v) return [keptTarget(face)];
    const show = kind !== 'style' ? PREVIEW.setting(kind, v) : LINE_SELECTS.has(id) ? PREVIEW.lineValue(idx, 'style', v) : null;
    return [target(sel, face, v, { pick: sel === own ? pick : null, preview: show && createDragPreview(app, show) })];
  });

/** The canvas as a lifted selector value's target, lit whether or not the drop changes anything. */
export const selectCanvasDrop = (app, { kind, v }, doc = document) => {
  if (kind === 'style') {
    const look = { style: v };
    return toolbarLookDrop(app, 'style', () => look);
  }
  const id = Object.keys(SELECT_KINDS).find((k) => SELECT_KINDS[k] === kind);
  const sel = id ? doc.getElementById(id) : null;
  return canvasDropHooks({
    frame: () => (sel ? canvasFrame(app) : null),
    act: () => setAndChange(sel, v),
    preview: createDragPreview(app, PREVIEW.setting(kind, v)),
  });
};
