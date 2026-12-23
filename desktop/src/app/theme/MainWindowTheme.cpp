// MainWindow's theming seam: what ThemePainter (and its theme pass, ThemePainterPaint.cpp) reaches the window
// through, and applyTheme(), which hands the pass to it.
#include "MainWindow.hpp"
#include "Notifications.hpp"
#include "SiblingWindows.hpp"
#include "../../support/look/LookRooms.hpp"

namespace stencil::gui {

  void MainWindow::applyTheme(bool keyed) { parts.theme.paint(keyed); }

  ThemePainter::Hooks MainWindow::themeSeam() {
    ThemePainter::Hooks h;
    h.acts = &acts;
    h.ctxMenu = &ctxMenu;
    h.keys = &keys;
    h.nameBar = &nameBar;
    h.painted = &painted;
    h.projectHost = &projectHost;
    h.settings = &settings;
    h.tools = &tools;
    h.units = &units;
    h.chatDockHost = &parts.chatDockHost;
    h.fullscreen = &parts.fullscreen;
    h.popover = &parts.popover;
    h.sourceOpener = &parts.sourceOpener;
    h.styleControls = &parts.styleControls;
    h.overlays = &overlays;
    h.console = &parts.console;
    h.dockChrome = &parts.dockChrome;
    h.exportMenus = &parts.exportMenus;
    h.tearingDown = [this] { return tearingDown; };
    h.editor = [this] { return editor; };
    h.selPanel = [this] { return selPanel; };
    h.selectedLineBar = [this] { return selectedLineBar; };
    h.chatDock = [this] { return chatDock; };
    h.chatSession = [this] { return chatSession.get(); };
    h.notify = [this] { return notify.data(); };
    h.buttonForAction = [this](QAction* act) { return buttonForAction(act); };
    h.canvas = [this] { return canvas; }, h.scroll = [this] { return scroll; };
    h.projectTitle = [this] { return projectTitle.get(); };
    h.applyImageFilter = [this](const QString& mode, bool asUndoStep) { applyImageFilter(mode, asUndoStep); };
    h.applySettings = [this](const Settings& s, bool persist) { applySettings(s, persist); };
    h.applyTheme = [this](bool keyed) { applyTheme(keyed); };
    h.execMaybePopover = [this](QDialog& dlg, QAction* opener) { return execMaybePopover(dlg, opener); };
    h.fitToWindow = [this] { fitToWindow(); };
    h.playImageArrival = [this] { playImageArrival(); };
    h.positionOverlayArrows = [this] { positionOverlayArrows(); };
    h.refreshActions = [this] { refreshActions(); };
    h.toolButtonIconColor = [this](QAction* a, const QColor& n, const QToolButton* b) { return toolButtonIconColor(a, n, b); };
    h.dressSiblings = [this](bool isOn) {
      for (MainWindow* other : SiblingWindows::windows()) if (other != this && support::LookRooms::isShared(other, this)) other->parts.theme.dressWindow(isOn);
    };
    h.updateColorSwatch = [this](QToolButton* btn, const QColor& color) { updateColorSwatch(btn, color); };
    return h;
  }
}  // namespace stencil::gui
