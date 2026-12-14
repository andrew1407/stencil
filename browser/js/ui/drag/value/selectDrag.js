// A selector's value dragged past the press slop: a row out of its open list (the row's ghost rides along) or
// the closed selector itself (a chip of its current label does), onto the canvas or another selector of its
// kind (value/selectTargets.js). A click still opens the list. Desktop twin: desktop/src/support/menu/SearchCombo.cpp.
import { wireIconDrag } from '../iconDrag.js';
import { canvasDropHooks } from '../canvasDrop.js';
import { valueDragHooks, createValueChip } from './session.js';
import { selectKindOf, selectTargets, selectCanvasDrop, optionLabel } from './selectTargets.js';

/** The drag hooks of row `li` (value `v`) of `sel`'s open list; `canvas` its own canvas-drop options, when the
 *  row's drop there does more than the selector's value would; `calm` runs as it lifts. */
export const selectRowHooks = (app, sel, li, v, { canvas = null, calm = null, doc = document } = {}) => {
  const kind = selectKindOf(sel);
  return valueDragHooks({
    lift: () => {
      calm?.();
      return { chip: null, value: { kind, v, own: sel, pick: () => li.click() } };
    },
    targets: (d) => selectTargets(app, d, doc),
    canvas: (d) => (canvas ? canvasDropHooks(canvas) : selectCanvasDrop(app, d, doc)),
  });
};

/** The drag hooks of the closed selector `sel` (its face `trigger`): it lifts its current value; `chipFor` is a
 *  test's seam. An open list lifts nothing. */
export const selectLiftHooks = (app, sel, trigger, { chipFor = createValueChip, doc = document } = {}) => valueDragHooks({
  lift: () => {
    const kind = selectKindOf(sel);
    if (!kind || trigger.getAttribute?.('aria-expanded') === 'true') return null;
    return { chip: chipFor(optionLabel(sel, sel.value)), value: { kind, v: sel.value, source: trigger } };
  },
  targets: (d) => selectTargets(app, d, doc),
  canvas: (d) => selectCanvasDrop(app, d, doc),
});

/** enhanceSelect's `lift` for `sel`: null when its value drags nowhere. */
export const selectLift = (app, sel) => (selectKindOf(sel)
  ? (trigger) => wireIconDrag(trigger, { ...selectLiftHooks(app, sel, trigger), ghost: false, enabled: () => !sel.disabled })
  : null);
