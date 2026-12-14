// ── Dropdown menus that escape their container ──────────────────────────────
// PORT of browser/js/ui/control/dropdownMenu.js — keep the two rule-for-rule; tests/lib/control/dropdownMenu.test.js
// carries the browser suite's cases. An open menu moves to <body>, placed in viewport coordinates and capped to the room
// available so a long list scrolls (the popup window is only ~400x600). While open it is NOT inside the component.
import { PRESS_SLOP_PX, restingRect, anchorMoved } from '../tip/popover.js';
import { surfaceIn, surfaceOut, menuIn, menuAway, settleGenie, SURFACE_MENU_IN_MS, SURFACE_MENU_OUT_MS } from '../motion.js';
import { revealChosen } from './menuScrollbar.js';

const GAP = 4;        // between trigger and menu
const MARGIN = 8;     // minimum distance to a viewport edge
const MAX_H = 280;    // the .accent-dd-menu cap, respected while fitting to the window
// The list is sand like every other surface (js/ui/motion.js), on the shared MENU clock —
// brisker than a window's, because a list is opened to be clicked rather than looked at.
const MENU_IN_MS = SURFACE_MENU_IN_MS, MENU_OUT_MS = SURFACE_MENU_OUT_MS;
// The motes come from the CARET at the trigger's right edge, not its horizontal centre (a wide
// select formed out of the middle of its label). Clamped to the centre for a narrow trigger.
const caretPoint = (r) => (r?.width > 0 && r.height > 0
  ? { x: Math.max(r.left + r.width / 2, r.right - 14), y: r.top + r.height / 2 } : null);
export const arrowBox = (p) => p && { left: p.x - 6, top: p.y - 6, width: 12, height: 12 };
const arrowAt = (r) => arrowBox(caretPoint(r));
export const menuDustPoint = (trigger) => caretPoint(trigger?.getBoundingClientRect?.());
// A list opened at a point (a dropped icon) stands it in for the trigger: its top-left corner lands there.
const pointBox = (p) => ({ left: p.x, right: p.x, top: p.y, bottom: p.y, width: 0, height: 0 });
const dustOf = (menu, at) => menu.__ddPoint ?? caretPoint(at);
// The slide entrance (menuFromAnchor) grows a list out of the point its motes fly from. `left`
// is its laid-out left edge; measured with the entrance held off when not given.
export const growFrom = (menu, point, { left = null, above = false } = {}) => {
  if (!menu?.style || !Number.isFinite(point?.x)) return;
  if (!Number.isFinite(left)) {
    const run = menu.style.animation;
    menu.style.animation = 'none';
    left = menu.getBoundingClientRect().left;
    menu.style.animation = run;
  }
  menu.style.transformOrigin = `${Math.round(point.x - left)}px ${above ? '100%' : '0px'}`;
};
// Where each portaled menu came from, so it can be put back exactly there.
const home = new WeakMap();

// Position an already-visible menu (portaled, position: fixed) against its trigger,
// in viewport coordinates.
// Below the trigger whenever the list fits there, as a native select opens; above only when it
// does not and above has more room (popoverPosition prefers the roomier side outright). Pure.
export const dropdownPosition = ({ anchor, box, viewport, gap = GAP, margin = MARGIN }) => {
  const below = anchor.bottom + gap;
  const fitsBelow = below + box.height <= viewport.height - margin;
  let top = fitsBelow || viewport.height - anchor.bottom >= anchor.top ? below : anchor.top - gap - box.height;
  top = Math.max(margin, Math.min(top, viewport.height - margin - box.height));
  const left = Math.max(margin, Math.min(anchor.left, viewport.width - margin - box.width));
  return { left, top };
};

export const placeMenu = (menu, trigger) => {
  if (!menu || !trigger || !trigger.getBoundingClientRect) return;
  const pt = menu.__ddPoint;
  const a = pt ? pointBox(pt) : restingRect(trigger);
  menu.__ddAt = a;   // the trigger's box the list was placed against, for the motes' anchor
  const vw = window.innerWidth;
  const vh = window.innerHeight;
  // The roomier side decides the cap (data-dd-fit: no cap but the window); dropdownPosition picks the side.
  const room = Math.max(vh - a.bottom, a.top) - GAP - MARGIN;
  menu.style.maxHeight = `${Math.max(120, Math.min(menu.dataset?.ddFit ? Infinity : MAX_H, Math.floor(room)))}px`;
  menu.style.minWidth = `${Math.round(a.width)}px`;
  // The layout size, not the painted one: the entrance starts at scale(0.66)
  // (menuFromAnchor), which placed a list flipped above its trigger over the trigger.
  const r = menu.getBoundingClientRect();
  const box = { width: menu.offsetWidth || r.width, height: menu.offsetHeight || r.height };
  const { left, top } = dropdownPosition({ anchor: a, box, viewport: { width: vw, height: vh }, gap: pt ? 0 : GAP });
  menu.style.left = `${Math.round(left)}px`;
  menu.style.top = `${Math.round(top)}px`;
  // A list that had to flip ABOVE its trigger grows out of its bottom edge instead of its
  // top one, so the open/close animation still comes from the corner nearest the control.
  menu.classList.toggle('dd-above', top < a.top);
  growFrom(menu, pt ?? menuDustPoint(trigger), { left, above: top < a.top });
};

// Show `menu` under `trigger`, or at the point `at`: move it to <body>, unhide it, and place it. Re-places on
// resize; a scroll that carries the trigger off calls `dismiss` (its owner's close), else the list follows it.
export const showMenu = (menu, trigger, { dismiss = null, at = null } = {}) => {
  if (!menu) return;
  unfollow(menu);   // a re-open while open (a second right-click) re-wires, never stacks
  if (!home.has(menu)) home.set(menu, { parent: menu.parentElement, next: menu.nextSibling });
  if (typeof document !== 'undefined' && menu.parentElement !== document.body) document.body.appendChild(menu);
  menu.classList.add('dd-portal');
  menu.hidden = false;
  menu.__ddPoint = at ? { x: at.x, y: at.y } : null;
  placeMenu(menu, trigger);
  revealChosen(menu);   // before the flight's picture: the list lands on the rows it opened with
  // Kept so hideMenu can send the motes back where they came from, whoever calls it.
  menu.__ddTrigger = trigger;
  // Placed first, so the motes stream at the box the list will actually occupy; they belong to
  // the trigger, their `anchor`. (surfaceIn settles the menu itself when it can't fly.)
  const flown = surfaceIn(menu, at ?? menuDustPoint(trigger), { ms: MENU_IN_MS, anchor: trigger, anchorBox: menu.__ddAt });
  if (!flown) menuIn(menu, at ? arrowBox(at) : arrowAt(trigger.getBoundingClientRect()));
  const off = (e) => !at && e?.type === 'scroll' && dismiss && !menu.contains?.(e.target) && anchorMoved(trigger, menu.__ddAt);
  const reflow = menu.__ddReflow = (e) => (off(e) ? dismiss() : placeMenu(menu, trigger));
  window.addEventListener('resize', reflow);
  window.addEventListener('scroll', reflow, true);
  if (!at) trackTrigger(menu, trigger);
};

// `resize`/`scroll` miss the moves that happen here — a chat panel sliding in re-lays the page
// under an open list. One rect read per frame, re-placed only when the trigger really moved.
const trackTrigger = (menu, trigger) => {
  if (typeof requestAnimationFrame !== 'function') return;
  let last = null;
  const step = () => {
    if (menu.hidden || menu.__ddTrigger !== trigger) { menu.__ddTrack = 0; return; }
    const r = trigger.getBoundingClientRect?.();
    const key = r && `${Math.round(r.left)},${Math.round(r.top)},${Math.round(r.width)}`;
    if (key && key !== last) {
      if (last !== null) placeMenu(menu, trigger);   // the first frame is showMenu's own
      last = key;
    }
    menu.__ddTrack = requestAnimationFrame(step);
  };
  menu.__ddTrack = requestAnimationFrame(step);
};

const unfollow = (menu) => {
  if (menu.__ddTrack && typeof cancelAnimationFrame === 'function') cancelAnimationFrame(menu.__ddTrack);
  menu.__ddTrack = 0;
  if (!menu.__ddReflow) return;
  window.removeEventListener('resize', menu.__ddReflow);
  window.removeEventListener('scroll', menu.__ddReflow, true);
  menu.__ddReflow = null;
};

// Hide `menu` and put it back where it was built, clearing everything showMenu set.
export const hideMenu = (menu) => {
  if (!menu) return;
  // Hidden at once; its cloud or picture flies at the box it was placed against, not a re-laid trigger.
  const at = menu.__ddAt || menu.__ddTrigger?.getBoundingClientRect?.();
  const away = !menu.hidden && menuAway(menu, arrowBox(dustOf(menu, at)));
  if (!away) surfaceOut(menu, menu.hidden ? null : dustOf(menu, at), { ms: MENU_OUT_MS, anchor: menu.__ddTrigger, anchorBox: at });
  settleGenie(menu);
  menu.__ddTrigger = menu.__ddAt = menu.__ddPoint = null;
  menu.hidden = true;
  unfollow(menu);
  menu.classList.remove('dd-portal');
  for (const prop of ['left', 'top', 'minWidth', 'maxHeight', 'transformOrigin']) menu.style[prop] = '';
  const h = home.get(menu);
  if (!h || !h.parent || menu.parentElement !== document.body) return;
  // The sibling it sat before may itself be gone by now; appending is then correct.
  const before = h.next && h.next.parentElement === h.parent ? h.next : null;
  h.parent.insertBefore(menu, before);
};

// Press-drag-release: past the slop the list opens, and the release picks the row under the pointer or,
// off the list, closes it; a press inside the slop stays a click. Desktop twin: support/menu/SearchCombo.
export const createDragPick = ({ open, close, isOpen, rowAt, inList, pick, slop = PRESS_SLOP_PX }) => {
  let press = null;
  let dragging = false;
  return {
    get active() { return dragging; },
    press(x, y) { press = { x, y }; dragging = false; },
    // The row under the pointer while dragging, else null.
    move(x, y) {
      if (!press) return null;
      if (!dragging) {
        if (Math.hypot(x - press.x, y - press.y) <= slop) return null;
        dragging = true;
        if (!isOpen()) open();
      }
      return rowAt(x, y);
    },
    // True when this release ended a drag, so the click it makes is the drag's, not the trigger's.
    release(x, y) {
      const was = dragging;
      press = null;
      dragging = false;
      const row = was ? rowAt(x, y) : null;
      if (row) pick(row);
      else if (was && isOpen() && !inList(x, y)) close();
      return was;
    },
    abort() { press = null; dragging = false; },
  };
};

export const DRAG_PICK_ROW_CLASS = 'dd-hover';
const swallowNextClick = () => {
  const stop = (e) => { e.stopImmediatePropagation(); e.preventDefault(); off(); };
  const off = () => window.removeEventListener('click', stop, true);
  window.addEventListener('click', stop, true);
  setTimeout(off, 0);
};
const within = (el, x, y) => {
  const r = el.getBoundingClientRect();
  return r.width > 0 && x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
};
// Rows are hit by their boxes, since a theme flood owns the hit test while it plays. Mouse and pen
// only: a touch drag scrolls.
export const wireDragPick = (trigger, menu, { open, close, isOpen = () => !menu.hidden,
                                              enabled = () => true, rows = '.accent-dd-opt' }) => {
  if (!trigger?.addEventListener || !menu) return null;
  const inList = (x, y) => !menu.hidden && within(menu, x, y);
  const rowAt = (x, y) => (inList(x, y) ? [...menu.querySelectorAll(rows)].find((li) => within(li, x, y)) ?? null : null);
  const machine = createDragPick({ open, close, isOpen, rowAt, inList, pick: (row) => row.click() });
  let marked = null;
  const mark = (row) => {
    if (row === marked) return;
    marked?.classList.remove(DRAG_PICK_ROW_CLASS);
    marked = row;
    row?.classList.add(DRAG_PICK_ROW_CLASS);
  };
  let pointerId = null;
  const listen = (on) => {
    const f = on ? 'addEventListener' : 'removeEventListener';
    window[f]('pointermove', onMove, true);
    window[f]('pointerup', onEnd, true);
    window[f]('pointercancel', onEnd, true);
  };
  const onMove = (e) => { if (e.pointerId === pointerId) mark(machine.move(e.clientX, e.clientY)); };
  const onEnd = (e) => {
    if (e.pointerId !== pointerId) return;
    listen(false);
    pointerId = null;
    mark(null);
    if (e.type !== 'pointerup') machine.abort();
    else if (machine.release(e.clientX, e.clientY)) swallowNextClick();
  };
  trigger.addEventListener('pointerdown', (e) => {
    if (e.button !== 0 || !e.isPrimary || e.pointerType === 'touch' || !enabled()) return;
    if (pointerId === null) listen(true);
    pointerId = e.pointerId;
    machine.press(e.clientX, e.clientY);
  });
  return machine;
};
