// The open popups' one Escape: the topmost list or menu owns the press and closes alone, so the window or the
// fullscreen it sits over stays. One capture listener per document, ahead of every bubbling Escape.
const stacks = new WeakMap();   // document → its layers, topmost last

const stackOf = (doc) => {
  let stack = stacks.get(doc);
  if (stack) return stack;
  stack = [];
  stacks.set(doc, stack);
  doc.addEventListener('keydown', (e) => {
    if (e.key !== 'Escape' || !stack.length) return;
    e.stopPropagation?.();
    stack.at(-1).close(e);
  }, true);
  return stack;
};

// `close(e)` runs on the Escape this layer owns; `on()` puts it on top (again), `off()` takes it out. `doc`: the
// page's document unless a surface is handed its own.
export const escapeLayer = (close, doc = null) => {
  const layer = { close };
  let held = null;
  const off = () => {
    const at = held ? held.indexOf(layer) : -1;
    if (at >= 0) held.splice(at, 1);
    held = null;
  };
  return {
    on() {
      const d = doc ?? globalThis.document;
      if (!d?.addEventListener) return;
      off();
      held = stackOf(d);
      held.push(layer);
    },
    off,
  };
};

// How many popups hold Escape in `doc` now (tests count it back to zero after a close).
export const escapeDepth = (doc = globalThis.document) => stacks.get(doc)?.length ?? 0;
