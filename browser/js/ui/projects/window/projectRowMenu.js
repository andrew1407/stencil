// The per-row "⋯" menu, one floating node reused by every row. Closes on click-away,
// Escape, or re-render (the list calls closeMenu() before it rebuilds).
import { SURFACE_MENU_IN_MS, SURFACE_MENU_OUT_MS } from '../../motion/surface/motion.js';
import { popupIn, popupOut } from '../../motion/control/popup.js';
import { rectCenter } from '../../motion/control/tips.js';
import { closeOnScrollAway } from '../../tip/popover.js';
import { menuItemButton, createRowSubmenu, wireActionItem } from './rowSubmenu.js';
import { escapeLayer } from '../../popup/escape.js';
import { flipAt, underAnchor, placePopup } from '../../popup/place.js';
import { dismissOn } from '../../popup/dismiss.js';

export const createProjectRowMenu = () => {
  let openMenu = null;
  let openAnchor = null;   // the control it belongs to: pressing it again closes, never reopens
  let openByButton = false;
  let menuPoint = null;
  let subs = [];
  let undismiss = () => {};
  const closeMenu = () => {
    if (!openMenu) return;
    for (const s of subs) s.hide();
    subs = [];
    // Back into that point as dust or, Sliding, a genie in its own layer; the node still goes NOW.
    popupOut(openMenu, menuPoint, SURFACE_MENU_OUT_MS);
    openMenu.remove();
    openMenu = openAnchor = null;
    undismiss();
    escape.off();
    scrollWatch(false);
  };
  // Its own control's click toggles it shut, so a press there is inside too.
  const inside = (t) => !openMenu || openMenu.contains(t) || subs.some((s) => s.contains(t)) || !!openAnchor?.contains?.(t);
  const escape = escapeLayer(() => closeMenu());
  // The list scrolling under it would strand it at its point; its own rows, its flyouts and the rest of the page scroll.
  const scrollWatch = closeOnScrollAway(() => openAnchor, (t) => !!openMenu?.contains(t) || subs.some((s) => s.contains(t)), () => closeMenu());
  // Opens under `anchor` (the "⋯" button), or at `point` ({x,y}) for a right-click; `from` is
  // where its dust gathers from and returns to when that is neither.
  const showMenu = (anchor, items, point = null, { from = null } = {}) => {
    // A menu its own button opened is toggled shut by it; a right-click (a point and no `from`) opens at
    // the cursor, and the button then opens it again from itself.
    const byButton = !point || !!from;
    const again = !!openMenu && openAnchor === anchor && openByButton && byButton;
    closeMenu();
    if (again) return;
    const menu = document.createElement('div');
    menu.className = 'project-menu';
    const run = (it, at) => { closeMenu(); it.onClick(at); };
    for (const it of items) {
      if (!it) continue;
      const b = menuItemButton(it);
      // A nested list flies out beside its item; moving onto any other item folds it.
      if (it.items) { subs.push(createRowSubmenu(b, it.items, run, () => subs)); menu.appendChild(b); continue; }
      b.addEventListener('mouseenter', () => { for (const s of subs) s.hide(); });
      // Each handler gets its row's rect, measured before the menu goes, so a window raised
      // from here grows out of the clicked row.
      wireActionItem(b, it, run);
      menu.appendChild(b);
    }
    document.body.appendChild(menu);
    placePopup(menu, (size, view) => (point ? flipAt(point, size, view) : underAnchor(anchor.getBoundingClientRect(), size, view)));
    openMenu = menu;
    openAnchor = anchor;
    openByButton = byButton;
    // The cursor for a right-click, the "⋯" button's centre otherwise.
    menuPoint = from || point || rectCenter(anchor);
    popupIn(menu, menuPoint, SURFACE_MENU_IN_MS);
    undismiss = dismissOn({ close: () => closeMenu(), inside, press: 'mousedown' });
    setTimeout(() => {
      if (openMenu !== menu) return;   // closed before this turn: nothing to take back
      escape.on();
      scrollWatch(true);
    }, 0);
  };

  return { showMenu, closeMenu };
};
