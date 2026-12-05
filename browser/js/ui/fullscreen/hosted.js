// The live toolbar row and points panel, shown in the fullscreen strips: moved in on entry and home on exit,
// so every control in a strip is the one the editor wires and gates. Desktop twin: its strip is the real
// toolbar (app/view/FullscreenController.hpp).

// A fold or a flight the list was in the middle of: the strip shows it open and still, as it stands at rest.
const LIST_FOLD = Object.freeze(['coord-collapsed', 'coord-folding', 'coord-veiled', 'surface-leaving', 'surface-forming']);
const COLLAPSED = 'coord-collapsed';
// The strip's own room: never wider than the strip, no card of its own, and its scroller ends at the strip's foot.
const LIST_STYLE = Object.freeze({ minWidth: '0', maxWidth: '100%', maxHeight: '100%', marginTop: '0', background: 'transparent' });
const CHEVRON = '#toggle-coord-panel';

// Moves `node` to the end of `host`; returns the move back to where it stood, which first undoes `dress(node)`.
export const hostIn = (node, host, dress = () => () => {}) => {
  if (!node || !host) return () => {};
  const parent = node.parentNode;
  const next = node.nextSibling ?? null;
  const undress = dress(node);
  host.appendChild(node);
  let home = false;
  return () => {
    if (home) return;
    home = true;
    undress();
    if (parent) parent.insertBefore(node, next?.parentNode === parent ? next : null);
  };
};

// The points panel as the strip wears it: open, unfolded and without its chevron (the strip hides on its own).
// The undress puts back the inline values it replaced and the fold the panel was folded in.
export const dressPointsList = (panel) => {
  const folded = panel.classList.contains(COLLAPSED);
  const had = Object.fromEntries(Object.keys(LIST_STYLE).map((k) => [k, panel.style[k] ?? '']));
  panel.classList.remove(...LIST_FOLD);
  Object.assign(panel.style, LIST_STYLE);
  const chevron = panel.querySelector(CHEVRON);
  const shown = chevron?.style.display ?? '';
  if (chevron) chevron.style.display = 'none';
  return () => {
    Object.assign(panel.style, had);
    if (folded) panel.classList.add(COLLAPSED);
    if (chevron) chevron.style.display = shown;
  };
};

// True while `el` stands in a fullscreen strip rather than in its own place.
export const isHosted = (el) => !!el?.closest?.('#fs-controls-panel, #fs-points-panel');
