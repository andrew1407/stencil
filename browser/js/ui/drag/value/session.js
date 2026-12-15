// One value (a colour or a number) dragged from its control: a chip of it rides beside the pointer,
// every target that can take it glows (the one under it brighter), the hovered one shows the value
// and previews it on the canvas, leaving puts both back, and the release applies it once. The canvas
// is one more target through canvasDropHooks. Desktop twin: desktop/src/support/drag/dropSpots.{hpp,cpp}.
import { markDropTarget } from '../iconDrag.js';
import { lookGhost } from '../look/ghost.js';

export const CHIP_OFFSET_PX = 12;   // right of and below the pointer, so the target under it stays in view
export const VALUE_CHIP_CLASS = 'value-drag-chip';

/** A chip of class `className`, `dress`ed before it lands on <body>, riding beside the pointer. */
export const createDragChip = (className, dress) => {
  const chip = document.createElement('div');
  chip.className = className;
  chip.setAttribute('aria-hidden', 'true');
  dress(chip);
  document.body.appendChild(chip);
  const look = lookGhost(chip);   // shards or a neon rim, as the motion mode gives an icon's ghost
  return {
    move(x, y) {
      chip.style.left = `${x + CHIP_OFFSET_PX}px`;
      chip.style.top = `${y + CHIP_OFFSET_PX}px`;
    },
    destroy() { look.destroy(); chip.remove(); },
  };
};

/** A chip that shows `text` (a number or a label). */
export const createValueChip = (text) => createDragChip(VALUE_CHIP_CLASS, (chip) => { chip.textContent = String(text); });

/** Laid out on the page: a target hidden or detached takes no drop. */
export const laidOut = (el) => !!el && el.isConnected !== false && (el.getClientRects?.().length ?? 0) > 0;

/** A target already holding the value: lit like any other, it shows no change and its drop changes nothing. */
export const keptTarget = (el) => ({ el, apply: () => {} });

// The canvas as one more target, last, so a field laid over it wins: its frame resolved as the drag starts.
const canvasTarget = (opts, p) => {
  if (!opts || opts.start?.(p) === false) return null;
  const el = opts.frame();
  return el ? { el, apply: (at) => opts.act(at), preview: opts.preview ?? null, keep: !!opts.keep } : null;
};

// `lift(p)` → { chip, value, release? } or null, `release()` run as the drag ends; `targets(value)` → the lit
// `{ el, apply(), preview?, face? }` (`face()` shows the value, returns its undo); `canvas(value)` → canvas-drop options.
export const valueDragHooks = ({ lift, targets, canvas = () => null }) => {
  let chip = null;
  let release = null;
  let lit = [];
  let over = null;
  let unface = null;
  let atNode = null;
  let atHit = null;
  const leave = () => {
    if (!over) return;
    markDropTarget(over.el, true, false);
    over.preview?.hide();
    unface?.();
    unface = null;
    over = null;
  };
  const end = () => {
    leave();
    release?.();
    release = null;
    chip?.destroy();
    chip = null;
    for (const t of lit) markDropTarget(t.el, false);
    lit = [];
    atNode = atHit = null;
  };
  // Asked at every move over a Lines table's worth of cells: the last node's answer is kept.
  const targetAt = (node) => {
    if (node !== atNode) {
      atNode = node;
      atHit = node ? lit.find((t) => t.el === node || !!t.el.contains?.(node)) ?? null : null;
    }
    return atHit;
  };
  return {
    start: (p) => {
      const got = lift(p);
      if (!got) return false;
      chip = got.chip;
      release = got.release ?? null;
      chip?.move(p.x, p.y);
      lit = [...targets(got.value), canvasTarget(canvas(got.value), p)].filter(Boolean);
      atNode = atHit = null;
      for (const t of lit) markDropTarget(t.el, true);
      return true;
    },
    move: (p) => {
      chip?.move(p.x, p.y);
      const t = targetAt(p.target);
      if (t && t === over && t.preview && !t.preview.shown) t.preview.show();   // a change from outside ended it
      if (t === over) return;
      leave();
      if (!t) return;
      over = t;
      markDropTarget(t.el, true, true);
      unface = t.face?.() ?? null;
      t.preview?.show();
    },
    drop: (p) => {
      const t = targetAt(p.target);
      if (t && t === over) { unface?.(); unface = null; over = null; }
      end();
      if (!t) return;
      if (t.preview) t.preview.commit(() => t.apply(p), { keep: !!t.keep });
      else t.apply(p);
    },
    cancel: end,
  };
};
