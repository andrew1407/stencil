#pragma once
#include <QPoint>
#include <QRect>

#include <functional>

class QAction;
class QMenu;
class QMenuBar;
class QWidget;

// Grow-from-the-cursor pop for the custom context menus; sibling of modalReveal's flight.
namespace stencil::support {

  // The desktop's own menu clock, ms, opening and closing alike — kept apart on purpose from the
  // browser's menus, which run motion.json's SURFACE_MENU_IN_MS / SURFACE_MENU_OUT_MS.
  inline constexpr int MENU_POPUP_DUST_MS = 340;
  // What a menu was armed with, so a test can read the clock back off it.
  inline constexpr const char* DUST_MS_PROP = "stencilDustMs";
  // A SELECT's popup — and the canvas context menu with its nested submenus — run 1.5x
  // this clock, opening and closing alike.
  inline constexpr int SELECT_POPUP_DUST_MS = 510;
  inline constexpr int CONTEXT_MENU_DUST_MS = 510;
  // A flyout opens flush against its parent's edge, never over it (browser contextMenu/model.js SUB_GAP).
  inline constexpr int SUBMENU_GAP = 0;

  // Call BEFORE exec()/popup() with the GLOBAL click point; the flight starts on the
  // menu's own Show, so it survives the blocking exec(). No-op headless / STENCIL_NO_ANIM.
  void revealMenu(QMenu& menu, const QPoint& origin, int ms = MENU_POPUP_DUST_MS);

  // For a popup that is NOT a QMenu (a QComboBox's list): call once it is on screen and sized.
  // Under 'slide' it grows from the same origin instead (popupSlide.hpp).
  bool revealPopup(QWidget& popup, QWidget* anchor, int ms = MENU_POPUP_DUST_MS);

  // Call before or after hiding: grab() still renders a hidden widget.
  bool dismissPopup(QWidget& popup, QWidget* anchor, int ms = MENU_POPUP_DUST_MS);

  // Origin is read from `parentAction`'s row at Show time. Call once, right after constructing `sub`.
  void revealSubmenu(QMenu& sub, QMenu& parent, QAction& parentAction,
                     int ms = MENU_POPUP_DUST_MS);

  // GLOBAL centre of `action`'s ▸ on `parent` (browser contextMenu/nav.js subPoint); null off-row.
  QPoint submenuArrowPoint(const QMenu& parent, QAction* action);

  // No-op for a native (OS-drawn) bar — nothing Qt-rendered to grab.
  void revealMenuBarMenu(QMenu& menu, QMenuBar& bar);
  // The same once the bar has moved in or out of the window: the reveal it had goes first.
  void rearmMenuBarReveal(QMenu& menu, QMenuBar& bar);

  // For a menu hanging off a CONTROL: survives repeated shows, so wire it once after building.
  // A press on `anchor` while the menu is up only closes it (closeOnTriggerPress).
  void revealMenuFrom(QMenu& menu, QWidget* anchor);

  // A press inside `globalZone` (GLOBAL, read per press) closes the menu without reaching what is
  // under it, so the trigger's own click does not open it again (browser projectRowMenu.js openAnchor).
  void closeOnTriggerPress(QMenu& menu, std::function<QRect()> globalZone);

}  // namespace stencil::support
