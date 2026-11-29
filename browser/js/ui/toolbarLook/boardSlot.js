// The gap a drag opens on the Top menu look board: where in a row of items (or sections) a drop at the
// pointer lands, the placeholder that holds that place, and the slide the others make around it.
import { motionReduced } from '../motion/motionPrefs.js';

const SLIDE_MS = 160;   // ms, the others moving aside for the gap

// Where among `els` a drop at (x, y) lands: before the first on a lower row, or on the pointer's row the
// first whose middle is right of it; past them all, the end.
export const insertionIndex = (els, x, y) => {
  const i = els.findIndex((el) => {
    const r = el.getBoundingClientRect();
    return y < r.top || (y <= r.bottom && x < r.left + r.width / 2);
  });
  return i < 0 ? els.length : i;
};

// Runs `mutate`, then slides every child of `containers` from where it stood to where it now stands.
export const slide = (containers, mutate) => {
  if (motionReduced()) { mutate(); return; }
  const before = new Map(containers.flatMap((c) => [...c.children]).map((k) => [k, k.getBoundingClientRect()]));
  mutate();
  for (const [kid, was] of before) {
    if (!kid.isConnected || kid.classList.contains('tl-placeholder')) continue;
    const now = kid.getBoundingClientRect();
    const dx = was.left - now.left, dy = was.top - now.top;
    if (dx || dy) kid.animate([{ transform: `translate(${dx}px, ${dy}px)` }, { transform: 'none' }], { duration: SLIDE_MS, easing: 'ease-out' });
  }
};

// A dashed box the dragged thing's size, standing where it would land.
export const makePlaceholder = (source, kind) => {
  const r = source.getBoundingClientRect();
  const el = document.createElement('div');
  el.className = `tl-placeholder tl-placeholder-${kind}`;
  el.style.width = `${r.width}px`;
  el.style.height = `${r.height}px`;
  return el;
};

// How many of `selector` stand before `placeholder` among its siblings, `source` aside.
export const placeIndex = (placeholder, selector, source) => {
  let n = 0;
  for (let el = placeholder.previousElementSibling; el; el = el.previousElementSibling) if (el !== source && el.matches(selector)) n++;
  return n;
};
