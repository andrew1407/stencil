import { isTypingInFocus } from '../../utils.js';
import { fillAccentMenu, markSelected } from '../accent/picker.js';
import { closeOnScrollAway, createModalOpenGesture } from '../tip/popover.js';
import { motionMs, motionReduced } from '../motion/motionPrefs.js';
import { SURFACE_MENU_IN_MS, SURFACE_MENU_OUT_MS } from '../motion/surface/motion.js';
import { surfaceIn, surfaceOut } from '../motion/surface/surfaces.js';
import { genieAway, menuIn, settleGenie, MENU_GENIE_MS } from '../motion/genie/window.js';
import { rectCenter } from '../motion/control/tips.js';
import { subscribe, EVENTS } from '../../eventBus/appBus.js';
import { attachMenuScrollbar } from '../control/menuScrollbar.js';
import { growFrom } from '../control/dropdownMenu.js';
import { onAltKeys, pointerIn, wirePeekBox, wireReleasePick } from '../tip/altPeek.js';
import { escapeLayer } from '../popup/escape.js';
// The logo's accent preset menu (right-click / Alt-hover): the Visuals dialog's rows on the
// shared popup motion.
// Sliding pours the menu out of the logo and back; true when it flew home.
const pourHome = (menu, logo) => {
  const poured = genieAway(menu, logo, { ms: MENU_GENIE_MS });
  settleGenie(menu);
  return poured;
};

export function wireLogoAccentMenu(logo, wrap, app) {
  // Non-modal — it only borrows the shared popup motion. Selecting applies through the same
  // setAccent path as the click-cycle, with the logo as the swap origin.
  const menu = wrap.querySelector?.('.logo-accent-menu');
  let resetRowHover = null;
  let menuCloseTimer = null;
  let menuCloseDone = null;
  // 'peek' (Alt-opened) or 'sticky' (right-click); only the Alt+click no-op needs it.
  let menuKind = null;
  let offAccentMoved = null;
  let pendingKind = null;
  const menuShowing = () => !!menu && !menu.hidden && !menu.classList.contains('dd-closing');
  const reducedMotion = () => motionReduced();
  const onDocDown = (e) => { if (!wrap.contains(e.target)) closeMenu(); };
  const escape = escapeLayer(() => closeMenu());
  // The event carries the NEW value (app.accent lands a beat later); a custom hex marks nothing.
  const onAccentMoved = (e) => {
    if (!menu || menu.hidden) return;
    const v = typeof e.detail === 'string' ? e.detail : (app.customAccent ? null : app.accent);
    markSelected(menu, v && /^#/.test(v) ? null : v);
  };
  // The list is sand: it forms from motes out of the logo and pours back into it on the
  // shared menu clock; the `hidden` / `.dd-closing` hooks are unchanged.
  const MENU_IN_MS = SURFACE_MENU_IN_MS;
  const MENU_OUT_MS = SURFACE_MENU_OUT_MS;
  const logoPoint = () => rectCenter(wrap);
  const dustMenu = (enter) => {
    if (!menu) return;
    const point = reducedMotion() ? null : logoPoint();
    if (!(enter ? surfaceIn : surfaceOut)(menu, point, { ms: enter ? MENU_IN_MS : MENU_OUT_MS }) && enter && point) menuIn(menu, wrap);
  };
  const openMenu = () => {
    if (!menu) return;
    if (pendingKind) menuKind = pendingKind;
    if (!menu.childElementCount) {
      // A pick applies and closes (hovering already previews). Rows are built once.
      resetRowHover = fillAccentMenu(menu,
                     (key) => { app.accents.setAccent(key, logo); markSelected(menu, key); if (!release.picking()) closeMenu(); },
                     { on: (key) => app.accents.previewAccent?.(key, logo), off: () => app.accents.endAccentPreview?.(logo) });
    }
    markSelected(menu, app.customAccent ? null : app.accent);
    // Content-sized (components/accentPicker.css lifts the 280px cap), capped at the space
    // under the logo so only a too-short window scrolls.
    const r = wrap.getBoundingClientRect?.();
    if (r && typeof window !== 'undefined' && typeof window.innerHeight === 'number') {
      menu.style.maxHeight = `${Math.max(90, window.innerHeight - r.bottom - 18)}px`;
    }
    // Reopening mid-close: the exit's animationend must not hide the fresh menu.
    clearTimeout(menuCloseTimer);
    if (menuCloseDone) menu.removeEventListener('animationend', menuCloseDone);
    menu.classList.remove('dd-closing');
    menu.hidden = false;
    growFrom(menu, logoPoint());   // the slide grows out of the logo, as the motes do
    // Measurable only once shown, and the cap above decides whether there is a thumb at all.
    attachMenuScrollbar(menu);
    dustMenu(true);
    // Same refs, so a reopen can't double-register.
    listen('addEventListener');
    offAccentMoved = subscribe(EVENTS.accentChanged, onAccentMoved);
  };
  const scrollWatch = closeOnScrollAway(() => wrap, (t) => !!menu?.contains(t), () => closeMenu());   // its own rows scroll
  const listen = (f) => { document[f]('pointerdown', onDocDown, true); escape[f === 'addEventListener' ? 'on' : 'off'](); scrollWatch(f === 'addEventListener'); };
  const closeMenu = () => {
    if (!menu || menu.hidden || menu.classList.contains('dd-closing')) return;
    // Reverts to the committed accent and drops the row's latched hover (picker.js).
    resetRowHover?.();
    app.accents.endAccentPreview?.();
    menuKind = null;
    // A leaked popover mode would let a later Alt glide "close" a menu already gone.
    g.notifyClosed();
    listen('removeEventListener');
    offAccentMoved?.();
    offAccentMoved = null;
    menuCloseDone = (e) => {
      // animationend bubbles from every row's shimmer; only the menu's own animation counts.
      if (e && e.target !== menu) return;
      clearTimeout(menuCloseTimer);
      menu.removeEventListener('animationend', menuCloseDone);
      menu.hidden = true;
      menu.classList.remove('dd-closing');
      menu.__ddSbOff?.();
    };
    // Reduced motion neutralises the exit (overlays.css), and Sliding flies its picture home: both hide now.
    if (reducedMotion() || pourHome(menu, wrap)) { menuCloseDone(); return; }
    // Hidden once the exit has played, with a timer fallback so a neutralised animation
    // can never wedge the menu open.
    menu.classList.add('dd-closing');
    dustMenu(false);
    menuCloseTimer = setTimeout(menuCloseDone, motionMs(250));
    menu.addEventListener('animationend', menuCloseDone);
  };
  // A machine in the glide registry (ui/tip/popover.js), like every modal icon's mini window:
  // Alt+hover peeks, Alt released over it lingers; a right-click open is 'sticky'.
  const g = createModalOpenGesture({
    openFull: () => {},
    openPopover: () => openMenu(),
    closePopover: () => closeMenu(),
    isPopoverOpen: menuShowing,
    // Engaged at release time = the pointer rests inside the menu (peek → linger).
    isPeekEngaged: () => pointerIn(menu),
  });
  const altPeek = () => { pendingKind = 'peek'; g.altHover(); pendingKind = null; };
  wrap.addEventListener('contextmenu', (e) => {
    e.preventDefault();
    if (menuShowing() && menuKind === 'sticky') closeMenu(); else { pendingKind = 'sticky'; g.contextmenu(); pendingKind = null; }
  });
  // Both orders (mirrors popover.js wireModalOpenGestures); only the key route defers to a
  // focused text control, and preventDefault keeps bare Alt off the browser's menu bar.
  wrap.addEventListener('mouseenter', (e) => { if (e.altKey) altPeek(); });
  onAltKeys({
    press: (e) => {
      if (!wrap.matches?.(':hover') || isTypingInFocus()) return;
      e.preventDefault?.();
      altPeek();
    },
  });
  // A peek released on a colour picks it and stays up, lingering like any peek released inside;
  // its release also answers a blur.
  const release = wireReleasePick(menu, g, '.accent-dd-opt',
                                  { isPeek: () => menuKind === 'peek', isShowing: menuShowing });
  // A swap's synthetic leave lands on a lingering menu with every pick: the flood-safe watcher
  // waits the swap out, then the pointer's real place decides.
  if (menu) wirePeekBox(menu, g);

  // menuKind is a getter — it changes.
  return { menuShowing, closeMenu, altPeek, menuKind: () => menuKind };
}
