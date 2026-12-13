// The seam the pairing (PairWindow.hpp) reaches the window through: its projects, canvas and remote link, the
// controller it makes, and the toasts, the action pass and the popover its Pairing window opens through.
#include "MainWindow.hpp"
#include "Notifications.hpp"

namespace stencil::gui {

  PairWindow::Hooks MainWindow::pairSeam() {
    PairWindow::Hooks h;
    h.projectHost = &projectHost;
    h.remote = &remote;
    h.settings = &settings;
    h.acts = &acts;
    h.pairing = &pairing;
    h.canvas = [this] { return canvas; };
    h.notify = [this] { return notify.data(); };
    h.remoteSync = [this] { return remoteSync.get(); };
    h.projectTitle = [this] { return projectTitle.get(); };
    h.ensureConnections = [this] { return ensureConnections(); };
    h.currentLayoutMeta = [this] { return currentLayoutMeta(); };
    h.refreshActions = [this] { refreshActions(); };
    h.execMaybePopover = [this](QDialog& dlg, QAction* opener) { return execMaybePopover(dlg, opener); };
    return h;
  }

  QString MainWindow::viewerRefusal(bool say) { return parts.pair.viewerRefusal(say); }

}  // namespace stencil::gui
