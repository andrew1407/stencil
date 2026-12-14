// Dragging one colour swatch onto another copies its colour: past the press slop a chip of the
// colour rides beside the pointer, every swatch it can land on glows (the one under it brighter), and
// the one it is released on takes it through its own change path (./value/session.js). A swatch is
// wired on its first press, so rows and dialogs built later join. Line and point swatches also land on
// the canvas and the Lines-table titles. Desktop twin: desktop/src/support/drag/colorDrag.{hpp,cpp}.
import { wireIconDrag } from './iconDrag.js';
import { toolbarLookDrop } from './canvasDrop.js';
import { swatchOf, liveSwatches, colorToApply, showsColor, liftableColor, bindSwatchApp, ROW_SWATCHES } from './colorDragSwatches.js';
import { valueDragHooks, keptTarget, createDragChip, CHIP_OFFSET_PX } from './value/session.js';
import { SELECTION_SWATCHES } from './value/swatchPreviews.js';
import { titleTargets } from './value/titles.js';
import { revealInPlace } from '../motion/control/modeGhost.js';

export const CHIP_CLASS = 'color-drag-chip';
// On <html> while a colour rides the pointer: a hover-only swatch marked REVEAL_CLASS (the project colour) shows for
// it (css/layout/topbar.css), arriving and leaving in the interface motion as a hover would show it.
export const DRAGGING_CLASS = 'color-dragging';
export const REVEAL_CLASS = 'color-drag-reveal';
const unseen = (el) => getComputedStyle(el).visibility === 'hidden';
const revealForDrag = (root) => {
  const doc = root?.ownerDocument;
  const shown = typeof getComputedStyle === 'function'
    ? [...(doc?.querySelectorAll?.(`.${REVEAL_CLASS}`) ?? [])].filter((b) => b.style?.display !== 'none' && unseen(b)) : [];
  root?.classList?.add(DRAGGING_CLASS);
  for (const b of shown) revealInPlace(b, true, { brisk: true });
  return () => {
    root?.classList?.remove(DRAGGING_CLASS);
    const leaving = shown.filter(unseen);   // a hovered name keeps its swatch
    root?.classList?.add(DRAGGING_CLASS);
    for (const b of leaving) revealInPlace(b, false, { brisk: true });   // photographed before the class hides it
    root?.classList?.remove(DRAGGING_CLASS);
  };
};
export { CHIP_OFFSET_PX };
// A swatch under an open window's backdrop cannot be reached, so a drag stays in its own layer.
const layerOf = (el) => el.closest?.('.app-modal-overlay') ?? null;

// The toolbar swatches every line can be made to wear, [field id → app colour key].
export const CANVAS_SWATCHES = Object.freeze({ 'line-color': 'color', 'point-color': 'pointColor' });

/** The canvas as a swatch's extra target: lit while a line can take the swatch's colour, even one it already wears.
 *  `lookOf()` names that colour when the drag starts; the toolbar's own when left out. */
export const swatchCanvasDrop = toolbarLookDrop;

const createChip = (color) => createDragChip(CHIP_CLASS, (chip) => chip.style.setProperty('--chip-color', color));

// A lit swatch, its hover preview (a colour that changes the picture) bound; one already showing it is kept.
const swatchTarget = (from, t) => {
  const color = colorToApply(from, t);
  if (!color) return null;
  if (showsColor(t, color)) return keptTarget(t.el);
  const hover = t.hover?.(color) ?? null;
  return { el: t.el, apply: () => t.apply(color), preview: hover?.preview ?? null, face: hover?.face ?? null };
};

/** One swatch's drag hooks for wireIconDrag. `canvas`: canvasDropHooks for the canvas as one more
 *  target (swatchCanvasDrop), or null; `extra(color)`: more targets (the Lines-table titles). */
export const colorDragHooks = (el, { chipFor = createChip, targets = liveSwatches, canvas = null, extra = () => [] } = {}) =>
  valueDragHooks({
    lift: () => {
      const source = swatchOf(el);
      const color = source?.enabled() ? source.read() : null;
      if (!liftableColor(color)) return null;
      const chip = chipFor(color);
      const hide = revealForDrag(globalThis.document?.documentElement);
      const done = chip.destroy;
      chip.destroy = () => { hide(); done.call(chip); };
      return { chip, value: { source, color } };
    },
    targets: ({ source, color }) => {
      const layer = layerOf(source.el);
      return [
        ...targets().filter((t) => t.el !== source.el && layerOf(t.el) === layer).map((t) => swatchTarget(source, t)),
        ...(layer ? [] : extra(color)),
      ];
    },
    canvas: () => canvas,
  });

// The swatches whose colour every line can be made to wear: the toolbar's (its look), a Lines-table
// row's and the selected-line bar's line and point swatches (their own colour).
export const swatchCanvas = (app, el) => {
  if (CANVAS_SWATCHES[el.id]) return swatchCanvasDrop(app, CANVAS_SWATCHES[el.id]);
  const cls = Object.keys(ROW_SWATCHES).find((c) => el.classList?.contains(c));
  const kind = cls ? ROW_SWATCHES[cls] : SELECTION_SWATCHES[el.id];
  if (kind !== 'color' && kind !== 'pointColor') return null;
  return swatchCanvasDrop(app, kind, () => ({ [kind]: swatchOf(el)?.read() ?? null }));
};

/** Every colour swatch under `root` becomes a drag source the first time it is pressed. */
export const wireColorDrag = (app, root = document) => {
  bindSwatchApp(app);
  const wired = new WeakSet();
  root.addEventListener('pointerdown', (e) => {
    const s = e.target?.nodeType === 1 ? swatchOf(e.target) : null;
    if (!s || wired.has(s.el)) return;
    wired.add(s.el);
    // Added during this press's capture phase, so the press itself reaches it at the swatch.
    const canvas = swatchCanvas(app, s.el);
    const extra = (color) => titleTargets(app, 'color', color);
    wireIconDrag(s.el, { ...colorDragHooks(s.el, { canvas, extra }), ghost: false, enabled: () => !!swatchOf(s.el)?.enabled() });
  }, true);
};
