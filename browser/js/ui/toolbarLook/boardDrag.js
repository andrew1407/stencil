// Dragging on the Top menu look board, by pointer so a finger drags as a mouse does. While a drag runs, a
// placeholder stands where the drop would land and the others slide aside for it: an item between any two
// items of any section, in a gap or the free space after them, or onto the ＋ tile for a new section.
import { moveToolbarItem, moveToolbarSection, newToolbarSection, sameToolbarLayout, isLockedItem } from '../../core/settings/toolbarLayout.js';
import { insertionIndex, slide, makePlaceholder, placeIndex } from './boardSlot.js';

const START_PX = 5;   // travel before a press becomes a drag, so a click still toggles

// The containers whose children may move when the placeholder does.
const movers = (root) => [root, ...root.querySelectorAll('.tl-items')];
const isRightHalf = (el, x) => { const r = el.getBoundingClientRect(); return x > r.left + r.width / 2; };

// Where an item's placeholder goes for the pointer at (x, y): before or after the item under it, else by
// the rows of the section under it; over nothing of a section, it stays put.
const itemSpot = (root, press, hit, x, y) => {
  const secEl = hit?.closest('.tl-section');
  if (!secEl) return null;
  const row = secEl.querySelector('.tl-items');
  const items = [...row.querySelectorAll('.tl-item')].filter((el) => el !== press.source);
  const over = hit.closest('.tl-item');
  const at = over && over !== press.source ? items.indexOf(over) + (isRightHalf(over, x) ? 1 : 0) : insertionIndex(items, x, y);
  return { parent: row, before: items[at] ?? null };
};

const sectionSpot = (root, press, hit, x, y) => {
  const sections = [...root.querySelectorAll('.tl-section')].filter((el) => el !== press.source);
  return { parent: root, before: sections[insertionIndex(sections, x, y)] ?? root.querySelector('.tl-new') };
};

const SPOTS = Object.freeze({ item: itemSpot, section: sectionSpot });

// The layout a drop makes, read off where the placeholder stands; null where it cannot land.
const dropped = (press, layout) => {
  if (press.isOnPlus) return press.kind === 'item' ? newToolbarSection(layout, press.id) : null;
  const ph = press.placeholder;
  if (press.kind === 'section') {
    const at = placeIndex(ph, '.tl-section', press.source);
    const from = layout.sections.findIndex((s) => s.id === press.id);
    return moveToolbarSection(layout, press.id, at + (from < at ? 1 : 0));
  }
  const secId = ph.closest('.tl-section')?.dataset.section;
  const sec = layout.sections.find((s) => s.id === secId);
  if (!sec) return null;
  const at = placeIndex(ph, '.tl-item', press.source);
  const from = sec.items.findIndex((it) => it.id === press.id);
  return moveToolbarItem(layout, press.id, secId, at + (from >= 0 && from < at ? 1 : 0));
};

// The locked icon's section always shows, as normalizeToolbarLayout has it on Save: a drop into a left-out one brings it back.
const showingLocked = (layout) => layout && { sections: layout.sections.map((s) => (s.hidden && s.items.some((it) => isLockedItem(it.id)) ? { ...s, hidden: false } : s)) };

// Over ＋ the item lands in a new section: the tile lights and grows, and no gap stands in the row it last passed.
const setOnPlus = (root, press, isOn) => {
  if (press.isOnPlus === isOn) return;
  press.isOnPlus = isOn;
  slide(movers(root), () => {
    root.querySelector('.tl-new')?.classList.toggle('tl-drop-into', isOn);
    press.placeholder.classList.toggle('tl-placeholder-away', isOn);
  });
};

// `get()` the layout shown, `commit(next)` a moved one. Returns the teardown.
export const wireBoardDrag = (root, { get, commit }) => {
  let press = null;   // { kind, id, source, x0, y0, ghost?, placeholder?, isOnPlus? }
  let shouldSwallowClick = false;

  const end = () => {
    if (press?.ghost) {
      press.ghost.remove();
      press.placeholder.remove();
      press.source.style.display = '';
      root.classList.remove('tl-dragging-item', 'tl-dragging-section');
      document.documentElement.classList.remove('tl-grabbing');
      root.querySelector('.tl-new')?.classList.remove('tl-drop-into');
    }
    press = null;
  };
  const start = (e) => {
    const r = press.source.getBoundingClientRect();
    press.ghost = press.source.cloneNode(true);
    press.ghost.classList.add('tl-ghost');
    press.ghost.style.width = `${r.width}px`;
    press.dx = e.clientX - r.left;
    press.dy = e.clientY - r.top;
    document.body.append(press.ghost);
    press.placeholder = makePlaceholder(press.source, press.kind);
    root.classList.add(press.kind === 'item' ? 'tl-dragging-item' : 'tl-dragging-section');
    document.documentElement.classList.add('tl-grabbing');
    slide(movers(root), () => { press.source.after(press.placeholder); press.source.style.display = 'none'; });
  };
  const follow = (x, y) => {
    const hit = document.elementFromPoint(x, y);
    const plus = press.kind === 'item' ? hit?.closest('.tl-new') : null;
    setOnPlus(root, press, !!plus);
    if (plus || !hit || !root.contains(hit) || hit.closest('.tl-placeholder')) return;
    const spot = SPOTS[press.kind](root, press, hit, x, y);
    if (!spot || (press.placeholder.parentElement === spot.parent && press.placeholder.nextElementSibling === spot.before)) return;
    slide(movers(root), () => spot.parent.insertBefore(press.placeholder, spot.before));
  };

  const onDown = (e) => {
    if (e.button !== 0 || e.target.closest('.tl-head-btn, .tl-edit-chip, input')) return;
    // An item drags itself; anywhere else on a section — its caption, its gaps, its wrapped rows — drags the section.
    const item = e.target.closest('.tl-item');
    const source = item || e.target.closest('.tl-section');
    if (!source) return;
    press = { kind: item ? 'item' : 'section', id: item ? item.dataset.item : source.dataset.section, source, x0: e.clientX, y0: e.clientY };
  };
  const onMove = (e) => {
    if (!press) return;
    if (!press.ghost) {
      if (Math.hypot(e.clientX - press.x0, e.clientY - press.y0) < START_PX) return;
      start(e);
      // Taken only now: held from the press, it would retarget a plain click to the board.
      root.setPointerCapture?.(e.pointerId);
    }
    e.preventDefault();
    press.ghost.style.left = `${e.clientX - press.dx}px`;
    press.ghost.style.top = `${e.clientY - press.dy}px`;
    follow(e.clientX, e.clientY);
  };
  const onUp = () => {
    if (!press) return;
    const wasDragged = !!press.ghost;
    const next = wasDragged ? showingLocked(dropped(press, get())) : null;
    end();
    if (!wasDragged) return;
    shouldSwallowClick = true;
    setTimeout(() => { shouldSwallowClick = false; }, 0);
    if (next && !sameToolbarLayout(next, get())) commit(next);
  };
  const onClick = (e) => { if (shouldSwallowClick) { e.stopPropagation(); e.preventDefault(); shouldSwallowClick = false; } };

  const LISTENERS = Object.freeze([['pointerdown', onDown], ['pointermove', onMove], ['pointerup', onUp], ['pointercancel', end], ['click', onClick, true]]);
  for (const [type, fn, capture] of LISTENERS) root.addEventListener(type, fn, capture);
  return () => {
    end();
    for (const [type, fn, capture] of LISTENERS) root.removeEventListener(type, fn, capture);
  };
};
