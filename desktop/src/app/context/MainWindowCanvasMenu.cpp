// The seam the canvas context menu (CanvasContextMenu.hpp) reaches the window through: the rows it fills and
// syncs, the parts whose rows it borrows, and the appliers its filter and tint rows call.
#include "MainWindow.hpp"
#include "ChatSessionController.hpp"
#include "Notifications.hpp"

namespace stencil::gui {

  CanvasContextMenu::Hooks MainWindow::canvasMenuSeam() {
    CanvasContextMenu::Hooks h;
    h.window = this;
    h.acts = &acts;
    h.ctxMenu = &ctxMenu;
    h.overlays = &overlays;
    h.painted = &painted;
    h.projectHost = &projectHost;
    h.remote = &remote;
    h.settings = &settings;
    h.tools = &tools;
    h.units = &units;
    h.exportMenus = &parts.exportMenus;
    h.fullscreen = &parts.fullscreen;
    h.scriptHost = &parts.scriptHost;
    h.styleControls = &parts.styleControls;
    h.theme = &parts.theme;
    h.view = &parts.view;
    h.canvas = [this] { return canvas; };
    h.notify = [this] { return notify.data(); };
    h.scroll = [this] { return scroll; };
    h.chatSession = [this] { return chatSession.get(); };
    h.applyImageFilter = [this](const QString& mode, bool asUndoStep) { applyImageFilter(mode, asUndoStep); };
    h.applyTintColor = [this](const QColor& color, bool asUndoStep) { applyTintColor(color, asUndoStep); };
    h.persistSettings = [this] { persistSettings(); };
    return h;
  }

}  // namespace stencil::gui
