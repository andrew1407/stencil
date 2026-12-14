// A toolbar icon's dropdown list: a listbox portaled under its trigger (control/dropdownMenu.js), shut by a press
// outside both or by Escape (escape.js), opened by every modal icon's gestures (tip/popover.js) and lingering
// while the pointer is on it. The copy and the export menus are two of these.
import { showMenu, hideMenu } from '../control/dropdownMenu.js';
import { attachMenuScrollbar } from '../control/menuScrollbar.js';
import { wireModalOpenGestures } from '../tip/popover.js';
import { escapeLayer } from './escape.js';
import { setPointMenu } from './pointMenu.js';

// `canOpen()` gates the list, `build(menu)` refills it per open, `onClose()` runs after it hides, `openFull()` is
// the trigger's plain click; `scrollbar` draws a thumb on a list too tall for its cap; `eagerClick` as popover.js.
export const wireTriggerMenu = (trigger, { canOpen = () => true, build = null, onClose = null, openFull,
  scrollbar = false, eagerClick = false }) => {
  const menu = document.createElement('ul');
  menu.className = 'accent-dd-menu';
  menu.setAttribute('role', 'listbox');
  menu.hidden = true;
  trigger.insertAdjacentElement('afterend', menu);

  const onDocDown = (e) => { if (!trigger.contains(e.target) && !menu.contains(e.target)) close(); };
  const escape = escapeLayer(() => close());
  // `at`: the point a dropped trigger opens the list at, instead of under itself.
  const openPopover = (at = null) => {
    if (!canOpen() || (!build && !menu.hidden && !at)) return;
    build?.(menu);
    showMenu(menu, trigger, { dismiss: () => close(), at });
    if (scrollbar) attachMenuScrollbar(menu);   // only a list too tall for its cap draws a thumb
    document.addEventListener('pointerdown', onDocDown, true);
    escape.on();
  };
  const close = () => {
    if (menu.hidden) return;
    g.notifyClosed();
    document.removeEventListener('pointerdown', onDocDown, true);
    escape.off();
    hideMenu(menu);
    onClose?.();
  };
  const g = wireModalOpenGestures(trigger, {
    openFull: () => openFull({ menu, openPopover: () => openPopover(), close }),
    openPopover: () => openPopover(),
    closePopover: close,
    isPopoverOpen: () => !menu.hidden,
    isPeekEngaged: () => menu.matches(':hover'),
    ...(eagerClick ? { eagerClick: true } : {}),
  });
  menu.addEventListener('mouseenter', () => g.boxEnter());
  menu.addEventListener('mouseleave', () => g.boxLeave());
  setPointMenu(trigger, { openAt: openPopover, canOpen });
  return { menu, close, openAt: openPopover };
};
