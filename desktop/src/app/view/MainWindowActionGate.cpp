// The seam the action gate (ActionGate.hpp) reaches the window through: the actions and controls it gates, the
// state each gate reads, and the parts whose faces and rows follow it; refreshActions() hands the pass to it.
#include "MainWindow.hpp"

namespace stencil::gui {

  void MainWindow::refreshActions() { parts.actionGate.refresh(); }

  ActionGate::Hooks MainWindow::actionGateSeam() {
    ActionGate::Hooks h;
    h.acts = &acts;
    h.tools = &tools;
    h.nameBar = &nameBar;
    h.units = &units;
    h.ctxMenu = &ctxMenu;
    h.keys = &keys;
    h.settings = &settings;
    h.remote = &remote;
    h.projectHost = &projectHost;
    h.theme = &parts.theme;
    h.exportMenus = &parts.exportMenus;
    h.toolbarBuilder = &parts.toolbarBuilder;
    h.pairing = &pairing;
    h.canvas = [this] { return canvas; };
    h.zoom = [this] { return zoom; };
    h.projectTitle = [this] { return projectTitle.get(); };
    h.viewerRefusal = [this] { return viewerRefusal(); };
    return h;
  }

}  // namespace stencil::gui
