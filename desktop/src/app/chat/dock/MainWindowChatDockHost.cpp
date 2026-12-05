// The seam the chat dock's placement and motion (ChatDockHost.hpp) reaches the window through: the dock, the
// chat action and its button, fullscreen's state, and the chrome that follows the dock (its edge, the toasts).
#include "MainWindow.hpp"

namespace stencil::gui {

  ChatDockHost::Hooks MainWindow::chatDockHostSeam() {
    ChatDockHost::Hooks h;
    h.window = this;
    h.acts = &acts;
    h.chatDock = [this] { return chatDock; };
    h.tearingDown = [this] { return tearingDown; };
    h.narrow = [this] { return narrow.get(); };
    h.scroll = [this] { return scroll; };
    h.fullscreen = [this] { return &parts.fullscreen.state; };
    h.buttonForAction = [this](QAction* act) { return buttonForAction(act); };
    h.clearPopoverAnchor = [this] { parts.popover.clearAnchor(); };
    h.settleFoldLayout = [this] { parts.dockChrome.settleFoldLayout(); };
    h.positionChatEdge = [this] { parts.dockChrome.positionChatEdge(); };
    h.syncToastInset = [this] { parts.dockChrome.syncToastInset(); };
    h.chatEdge = [this] { return parts.dockChrome.chatEdge; };
    return h;
  }

}  // namespace stencil::gui
