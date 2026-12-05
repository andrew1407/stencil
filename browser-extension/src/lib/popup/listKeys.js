// A listbox popup driven from the keyboard while focus stays on its trigger (or its search field): ArrowUp/Down,
// Home/End move the active row, Enter picks it; the row is marked as the pointer marks it (.dd-hover) and named
// to assistive tech through aria-activedescendant. Escape is the popup's escape layer (escape.js).
const ACTIVE = 'dd-hover';
let ids = 0;

// `rows()` the pickable rows in order, `focusEl()` the element holding focus, `pick(row)` the choice; the first
// arrow starts from `current()` (the committed row) when no row is active yet.
export const listboxKeys = ({ rows, focusEl, pick, current = () => null }) => {
  let active = null;
  let holder = null;
  const mark = (row) => {
    active?.classList.remove(ACTIVE);
    active = row;
    if (!row) { holder?.removeAttribute('aria-activedescendant'); return; }
    row.classList.add(ACTIVE);
    if (!row.id) row.id = `dd-opt-${++ids}`;
    holder = focusEl();
    holder?.setAttribute('aria-activedescendant', row.id);
    row.scrollIntoView?.({ block: 'nearest' });
  };
  const step = (key) => {
    const list = rows();
    if (!list.length) return null;
    const from = list.includes(active) ? active : current();
    const at = list.indexOf(from);
    if (at >= 0 && from !== active) return from;
    if (key === 'Home') return list[0];
    if (key === 'End') return list.at(-1);
    if (key === 'ArrowDown') return list[at < 0 ? 0 : Math.min(at + 1, list.length - 1)];
    return list[at < 0 ? list.length - 1 : Math.max(at - 1, 0)];
  };
  const onKey = (e) => {
    if (['ArrowDown', 'ArrowUp', 'Home', 'End'].includes(e.key)) {
      if (e.target?.tagName === 'INPUT' && (e.key === 'Home' || e.key === 'End')) return;
      e.preventDefault();
      mark(step(e.key));
    } else if (e.key === 'Enter' && active && rows().includes(active)) {
      e.preventDefault();
      e.stopPropagation?.();
      pick(active);
    }
  };
  return {
    // `first` marks a row at once (the current value, or the first), as a native select opens on it.
    arm(first = null) {
      document.addEventListener('keydown', onKey, true);
      if (first) mark(first);
    },
    disarm() {
      document.removeEventListener('keydown', onKey, true);
      mark(null);
      holder = null;
    },
    active: () => active,
  };
};
