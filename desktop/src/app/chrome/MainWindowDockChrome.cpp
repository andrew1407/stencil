// The seam the dock chrome (DockChrome.hpp) reaches the window through: the docks and bars it moves, the window
// state their slides read, and the chat dock's host and fullscreen whose state the chevrons follow.
#include "MainWindow.hpp"
#include "Notifications.hpp"

namespace stencil::gui {

  DockChrome::Hooks MainWindow::dockChromeSeam() {
    DockChrome::Hooks h;
    h.window = this;
    h.acts = &acts;
    h.keys = &keys;
    h.overlays = &overlays;
    h.painted = &painted;
    h.panelSlide = &panelSlide;
    h.settings = &settings;
    h.tools = &tools;
    h.chatDockHost = &parts.chatDockHost;
    h.fullscreen = &parts.fullscreen;
    h.showCovered = [this] { return showCovered; };
    h.tearingDown = [this] { return tearingDown; };
    h.centralLayout = [this] { return centralLayout; };
    h.chatDock = [this] { return chatDock; };
    h.editor = [this] { return editor; };
    h.narrow = [this] { return narrow.get(); };
    h.notify = [this] { return notify.data(); };
    h.scroll = [this] { return scroll; };
    h.selectedLineBar = [this] { return selectedLineBar; };
    h.selectedLineDock = [this] { return selectedLineDock; };
    h.selPanel = [this] { return selPanel; };
    h.spinControlsPill = [this](bool animate) { spinControlsPill(animate); };
    return h;
  }

}  // namespace stencil::gui
