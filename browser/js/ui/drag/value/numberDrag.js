// A thickness or point-size number dragged past the press slop: onto the canvas every line takes it
// as the kind it is, onto a title as that title's kind, onto another field or cell as that one's.
// A plain click, typing, the spinners and a cell's double-click edit are untouched. Desktop twin:
// desktop/src/support/drag/colorDrag.{hpp,cpp}.
import { wireIconDrag } from '../iconDrag.js';
import { toolbarLookDrop } from '../canvasDrop.js';
import { valueDragHooks, createValueChip } from './session.js';
import { numberSourceOf, numberTargets } from './numberTargets.js';
import { titleTargets } from './titles.js';

/** The canvas as a number's target: every line takes `n` as its `prop`, lit while a line can take it. */
export const numberCanvasDrop = (app, prop, n) => {
  const look = { [prop]: n };
  return toolbarLookDrop(app, prop, () => look);
};

/** The drag hooks of the number at `el` (a field or a Lines-table cell); `chipFor` is a test's seam. */
export const numberDragHooks = (app, el, { chipFor = createValueChip, doc = document } = {}) => valueDragHooks({
  lift: () => {
    const s = numberSourceOf(app, el);
    const n = s ? s.read() : NaN;
    if (!Number.isFinite(n)) return null;
    return { chip: chipFor(n), value: { source: s.el, prop: s.prop, n } };
  },
  targets: (v) => [...numberTargets(app, v, doc), ...titleTargets(app, 'number', v.n, doc)],
  canvas: (v) => numberCanvasDrop(app, v.prop, v.n),
});

/** Every number source under `root` becomes a drag source the first time it is pressed. */
export const wireNumberDrag = (app, root = document) => {
  const wired = new WeakSet();
  root.addEventListener('pointerdown', (e) => {
    const s = e.target?.nodeType === 1 ? numberSourceOf(app, e.target) : null;
    if (!s || wired.has(s.el)) return;
    wired.add(s.el);
    // Added during this press's capture phase, so the press itself reaches it at the source.
    const enabled = () => !s.el.disabled && !s.el.querySelector?.('input');
    wireIconDrag(s.el, { ...numberDragHooks(app, s.el), ghost: false, enabled });
  }, true);
};
