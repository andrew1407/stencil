// A row of an open selector list dragged out: the list stays open, over the canvas or another selector
// of its kind (value/selectTargets.js) the row's value previews and leaving takes it back; released there
// it lands, anywhere else nothing changes. Works whatever the hover-preview setting says.
// Desktop twin: desktop/src/support/menu/SearchCombo.cpp.
import { canvasFrame } from './canvasDrop.js';
import { wireIconDrag } from './iconDrag.js';
import { selectRowHooks } from './value/selectDrag.js';
import { selectKindOf } from './value/selectTargets.js';
import { createDragPreview, PREVIEW } from '../../core/app/dragPreview.js';
import { canRestyle, restyleLines } from '../../core/line/restyle.js';
import { dressRowGhost } from './look/row.js';

// The toolbar selects whose value repaints the picture, [select id → setting key].
export const IMAGE_SELECTS = Object.freeze({ 'image-filter': 'imageFilter', 'compare-mode': 'compareMode' });
// The toolbar's Line style select: its rows restyle every line, as the toolbar swatches recolour them.
export const STYLE_SELECT = 'line-style';

// The row's canvas-drop options; `calm()` takes back a hover preview the list itself is showing
// before the drag's own begins, `show` previews the row and `then` follows the pick on a drop; a value
// the editor already holds is not picked again.
export const listItemDrop = (app, li, key, value, { calm = null, show = PREVIEW.setting(key, value), then = null } = {}) => ({
  frame: () => canvasFrame(app),
  act: () => { if (app[key] !== value) li.click(); then?.(); },
  preview: createDragPreview(app, show),
  start: () => { calm?.(); },
  dressGhost: dressRowGhost,
});

// A Line style row's drop: the pick, then every line restyled to it as one step where lines take edits.
export const styleRowDrop = (app, li, value, opts = {}) => listItemDrop(app, li, 'style', value, {
  ...opts, show: PREVIEW.toolbarStyle(value),
  then: () => { if (canRestyle(app, 'style')) restyleLines(app, 'style'); },
});

// enhanceSelect's `dragOut` for `sel`: null when its value drags nowhere. A toolbar row's canvas drop picks it too.
export const listDragOut = (app, sel) => {
  const calm = (st) => () => st?.restorePreview?.();
  const rows = (canvas) => (li, value, st) => wireIconDrag(li, {
    ...selectRowHooks(app, sel, li, value, { calm: calm(st), canvas: canvas?.(li, value, st) ?? null }), dressGhost: dressRowGhost });
  if (sel?.id === STYLE_SELECT) return rows((li, value, st) => styleRowDrop(app, li, value, { calm: calm(st) }));
  const key = IMAGE_SELECTS[sel?.id];
  if (key) return rows((li, value, st) => listItemDrop(app, li, key, value, { calm: calm(st) }));
  return selectKindOf(sel) ? rows(null) : null;
};
