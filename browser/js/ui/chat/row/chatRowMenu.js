// Right-click menu on transcript rows: the menu itself.
import { menuPopOrigin } from '../../motion/flip.js';
import { SURFACE_MENU_IN_MS, SURFACE_MENU_OUT_MS } from '../../motion/surface/motion.js';
import { surfaceIn, surfaceOut } from '../../motion/surface/surfaces.js';
import { menuIn, menuAway, pointBox } from '../../motion/genie/window.js';
import { chatRowMenuItems, selectionCoversRow } from './chatRowMenuModel.js';
import { pictureHandleAt } from './replyPictures.js';
import { createRowSubmenu } from '../../projects/window/rowSubmenu.js';
import { copyText } from '../../clipboard/text.js';
import { icon } from '../../icons.js';
import { notify } from '../../../utils.js';
import { publish, EVENTS } from '../../../eventBus/appBus.js';
import constants from '../../../../../common/config/constants.json' with { type: 'json' };
import { escapeLayer } from '../../popup/escape.js';
import { flipAt, placePopup } from '../../popup/place.js';
import { dismissOn } from '../../popup/dismiss.js';

const { POPOVER } = constants;

// One open menu app-wide: opening from the other surface or another row replaces it.
let rowMenuEl = null;
let rowMenuClose = null;
export const chatRowMenuOpen = () => !!rowMenuEl;
const closeChatRowMenu = () => { rowMenuClose?.(); };
// The jump pills stand down while any chat popup is up: one event on both edges, and a
// listener re-reads chatPopupOpen() rather than tracking its own state.
export const CHAT_POPUP_EVENT = EVENTS.chatPopup;
export const openComposerMenus = new Set();
export const chatPopupOpen = () => !!rowMenuEl || openComposerMenus.size > 0;
export const announcePopup = () => {
  publish(CHAT_POPUP_EVENT);
};

// One entry: a plain action, or (with `items`) a §14.2 destination list flown out beside it.
const menuEntry = (it, run, subs) => {
  const b = document.createElement('button');
  b.type = 'button';
  b.className = `chat-row-menu-item${it.items ? ' project-menu-item has-sub' : ''}`;
  b.innerHTML = icon(it.icon, { size: 15 });
  const label = document.createElement('span');
  label.textContent = it.label;
  b.appendChild(label);
  if (it.items) {
    const arrow = Object.assign(document.createElement('span'), { className: 'project-menu-arrow' });
    arrow.innerHTML = icon('chevron-right', { size: 13 });
    b.appendChild(arrow);
    subs.push(createRowSubmenu(b, it.items, (d) => run(d), () => subs));
    return b;
  }
  b.addEventListener('mouseenter', () => { for (const s of subs) s.hide(); });
  b.addEventListener('click', (e) => { e.stopPropagation(); run(it); });
  return b;
};

// `trigger` is the ⋯ that opened it: pressing it again closes the menu, never reopens it. `target` is what
// was pressed: a pictured reply saves the picture under it.
let rowMenuTrigger = null;
const openChatRowMenu = (row, x, y, hooks, trigger = null, target = null) => {
  const again = !!rowMenuEl && !!trigger && rowMenuTrigger === trigger;
  closeChatRowMenu();
  if (again) return;
  rowMenuTrigger = trigger;
  const menu = document.createElement('div');
  menu.className = 'chat-row-menu';
  const subs = [];
  const inSub = (t) => subs.some((s) => s.contains(t));
// Must not bubble to the ctx-menu's document mousedown closer; nor may a press in a flyout, which lives on <body>.
  menu.addEventListener('mousedown', (e) => e.stopPropagation());
  const keepSub = (e) => { if (inSub(e.target)) e.stopPropagation(); };
  document.body.addEventListener?.('mousedown', keepSub);
  const close = () => {
    if (rowMenuEl !== menu) return;
    rowMenuEl = null;
    rowMenuClose = null;
    for (const s of subs.splice(0)) s.hide();
    document.body.removeEventListener?.('mousedown', keepSub);
// Back into the point it grew out of: its picture or its copy fly on their own, so the node still goes now.
    if (!menuAway(menu, pointBox({ x, y }))) surfaceOut(menu, { x, y }, { ms: SURFACE_MENU_OUT_MS });
    menu.remove();
    announcePopup();
    undismiss();
    escape.off();
  };
  let undismiss = () => {};
  const escape = escapeLayer(() => close());
  const pic = pictureHandleAt(row, target);
  const act = {
    copy: async () => {
      if (!(await copyText(row.text))) notify('Could not copy the message', 'fail');
    },
    insert: () => hooks.onInsert?.(row.text),
    resend: () => hooks.onResend?.(row.text, row.attachments || [], { card: !!row.fromCard }),
    save: (it) => { if (pic) hooks.pictures?.saveAs(pic.still(), it.dest, it.open); },
    download: (it) => { if (pic) hooks.pictures?.download(it.what === 'frame' ? pic.still() : pic.pic); },
  };
  const run = (it) => { close(); act[it.id](it); };
  const destinations = pic ? hooks.pictures?.destinations?.() : [];
  for (const it of chatRowMenuItems(row, { destinations, clip: !!pic?.clip })) menu.appendChild(menuEntry(it, run, subs));
  document.body.appendChild(menu);
  const { left, top, width: mw, height: mh } = placePopup(menu, (size, view) => flipAt({ x, y }, size, view));
// The entry pop (animations/overlay/overlays.css menuPop) grows out of the open point; the plain
// pop is the fallback when motion.js cannot play dust.
  menu.style.transformOrigin = menuPopOrigin(x, y, { left, top, width: mw, height: mh });
  if (!surfaceIn(menu, { x, y }, { ms: SURFACE_MENU_IN_MS })) menuIn(menu, pointBox({ x, y }));
  rowMenuEl = menu;
  rowMenuClose = close;
  escape.on();   // at once: no Escape rides the opening right-click, and the context menu under it must not take one
  announcePopup();
  undismiss = dismissOn({ close, inside: (t) => menu.contains(t) || inSub(t) || !!trigger?.contains?.(t), scroll: true, blur: true });
};

// Touch has no hover: a long-press or a double-tap on a bubble opens the menu. Pure
// recognizer, timers injectable.
export const touchMenuGesture = (onOpen, {
  longPressMs = POPOVER.longPressMs, moveTol = POPOVER.pressSlopPx, doubleTapMs = POPOVER.doubleTapMs,
  setTimer = (fn, ms) => setTimeout(fn, ms), clearTimer = (t) => clearTimeout(t),
} = {}) => {
  let timer = null, sx = 0, sy = 0, key = null, moved = false, fired = false;
  let lastTapKey = null, lastTapAt = -Infinity;
  const stop = () => { if (timer != null) { clearTimer(timer); timer = null; } };
  return {
    start(k, x, y) {
      stop();
      key = k; sx = x; sy = y; moved = false; fired = false;
      timer = setTimer(() => { timer = null; fired = true; lastTapKey = null; onOpen(sx, sy); }, longPressMs);
    },
    move(x, y) {
      if (moved || Math.hypot(x - sx, y - sy) <= moveTol) return;
      moved = true;
      stop();
    },
// Returns true when this gesture opened the menu — the caller suppresses the native
// callout exactly then.
    end(now = Date.now()) {
      const tap = timer != null && !moved;
      stop();
      if (!tap) { const opened = fired; fired = false; if (!opened) lastTapKey = null; return opened; }
      if (lastTapKey === key && now - lastTapAt <= doubleTapMs) {
        lastTapKey = null;
        onOpen(sx, sy);
        return true;
      }
      lastTapKey = key; lastTapAt = now;
      return false;
    },
    cancel() { stop(); moved = true; fired = false; lastTapKey = null; },
  };
};

export const wireChatRowMenu = (transcript, hooks = {}) => {
  transcript.addEventListener('contextmenu', (e) => {
    const rowEl = e.target?.closest?.('.chat-msg');
    if (!rowEl || !transcript.contains(rowEl)) return;
    const row = rowEl._chatRow;
    if (!row || row.pending) return;
    if (selectionCoversRow(rowEl)) return;
    e.preventDefault();
    e.stopPropagation();
    openChatRowMenu(row, e.clientX ?? 0, e.clientY ?? 0, hooks, null, e.target);
  });
  transcript.addEventListener('click', (e) => {
    const btn = e.target?.closest?.('.chat-row-menu-btn');
    if (!btn || !transcript.contains(btn)) return;
    const rowEl = btn.closest('.chat-msg');
    const row = rowEl?._chatRow;
    if (!row || row.pending) return;
    e.preventDefault();
    e.stopPropagation();
    const r = btn.getBoundingClientRect?.();
    openChatRowMenu(row, r ? r.left : 0, r ? r.bottom + 4 : 0, hooks, btn, btn);
  });
  let touchRow = null, touchTarget = null;
  const gesture = touchMenuGesture((x, y) => {
    if (touchRow) openChatRowMenu(touchRow, x, y, hooks, null, touchTarget);
  });
  transcript.addEventListener('touchstart', (e) => {
    const t = e.touches?.[0];
    const rowEl = e.target?.closest?.('.chat-msg');
    const row = rowEl?._chatRow;
    if (!t || e.touches.length > 1 || !row || row.pending || !transcript.contains(rowEl)) {
      gesture.cancel();
      touchRow = touchTarget = null;
      return;
    }
    touchRow = row;
    touchTarget = e.target;
    gesture.start(rowEl, t.clientX, t.clientY);
  }, { passive: true });
  transcript.addEventListener('touchmove', (e) => {
    const t = e.touches?.[0];
    if (t) gesture.move(t.clientX, t.clientY);
  }, { passive: true });
  transcript.addEventListener('touchend', (e) => { if (gesture.end()) e.preventDefault(); });
  transcript.addEventListener('touchcancel', () => gesture.cancel());
};
