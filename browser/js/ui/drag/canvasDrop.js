// A toolbar action dropped on the canvas: while the drag is live the canvas frame glows as its
// target, brighter under the pointer, where a `preview` shows the action and leaving takes it back;
// released over it the action runs once, anywhere else nothing does. Desktop twin: installCanvasDrag
// in desktop/src/app/drag/toolbarDrags.{hpp,cpp}.
import { wireIconDrag, markDropTarget } from './iconDrag.js';
import { createDragPreview, PREVIEW } from '../../core/app/dragPreview.js';
import { canTakeToolbarLook, applyToolbarColor } from '../../core/line/toolbarColor.js';

/** The canvas frame every canvas drop lights. */
export const canvasFrame = (app) => app.canvas?.closest?.('.canvas-viewport') ?? null;

// `frame()` names the canvas frame when the drag starts (none: no drag); `act(p)` is the drop's work at release point p;
// `preview` a core/app/dragPreview.js session (show / hide / commit / cancel); `start` runs first.
export const canvasDropHooks = ({ frame, act, preview = null, keep = false, start = null }) => {
  let target = null;
  const over = (p) => !!target && !!p.target && (p.target === target || !!target.contains?.(p.target));
  const end = () => { markDropTarget(target, false); target = null; };
  return {
    start: (p) => {
      if (start?.(p) === false) return false;
      target = frame();
      if (!target) return false;
      markDropTarget(target, true);
      return true;
    },
    move: (p) => {
      const on = over(p);
      markDropTarget(target, true, on);
      if (preview && on !== preview.shown) (on ? preview.show() : preview.hide());
    },
    drop: (p) => {
      const hit = over(p);
      end();
      if (!hit) preview?.cancel();
      else if (preview) preview.commit(() => act(p), { keep });
      else act(p);
    },
    cancel: () => {
      end();
      preview?.cancel();
    },
  };
};

/** The canvas as a look's target: every line takes `lookOf()`'s `kind` (re-read as the drag starts), lit while a
 *  line can take it, even one already wearing it. */
export const toolbarLookDrop = (app, kind, lookOf = () => app) => {
  let look = lookOf();
  return canvasDropHooks({
    start: () => { look = lookOf(); },
    frame: () => (canTakeToolbarLook(app, kind, look) ? canvasFrame(app) : null),
    act: () => applyToolbarColor(app, kind, look),
    preview: createDragPreview(app, (a) => PREVIEW.toolbarColor(kind, look)(a)),
  });
};

export const wireCanvasDrop = (btn, opts) =>
  (btn ? wireIconDrag(btn, { ...canvasDropHooks(opts), enabled: opts.enabled, dressGhost: opts.dressGhost }) : null);
