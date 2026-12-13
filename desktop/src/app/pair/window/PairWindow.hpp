#pragma once
// The window's pairing: the PairController's hooks over the window's projects, canvas and remote link, a
// guest's end letting go of the host's work, the host's backing and the Pairing window. Browser twins:
// browser/js/net/pair/entries.js (a local project as a share entry, storeBacking) and guestEnd.js.
#include "RemoteSession.hpp"
#include "fileStore.hpp"

#include <QString>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

class QAction;
class QDialog;

namespace stencil::net::pair {
  struct PairBacking;
  struct PairEntry;
}

namespace stencil::gui {

  class CanvasWidget;
  class MainWindow;
  class Notifications;
  class PairController;
  class ProjectHost;
  class ProjectTitleController;
  class RemoteSyncController;
  struct RemoteState;
  struct Settings;
  struct WindowActions;

  class PairWindow {
   public:
    struct Hooks {
      ProjectHost* projectHost = nullptr;
      RemoteState* remote = nullptr;
      Settings* settings = nullptr;
      WindowActions* acts = nullptr;
      std::unique_ptr<PairController>* pairing = nullptr;   // the window's controller, made by setup()
      std::function<CanvasWidget*()> canvas;
      std::function<Notifications*()> notify;
      std::function<RemoteSyncController*()> remoteSync;
      std::function<ProjectTitleController*()> projectTitle;
      std::function<net::ConnectionManager*()> ensureConnections;
      std::function<fileStore::LayoutMeta()> currentLayoutMeta;
      std::function<void()> refreshActions;
      std::function<int(QDialog&, QAction* opener)> execMaybePopover;
    };
    PairWindow(MainWindow& w, Hooks hooks) : w(w), hooks(std::move(hooks)) {}

    void setup();
    std::optional<net::pair::PairEntry> entryOf(const QString& id);
    net::pair::PairBacking backing();   // PairWindowBacking.cpp
    void openDialog();
    QString viewerRefusal(bool say = false);   // pair §6b: why this editor takes no edit ('' = it does); toasted when `say`

   private:
    PairController* controller() const { return hooks.pairing->get(); }

    MainWindow& w;
    Hooks hooks;
    RemoteLink linkBeforePairing;
  };

}  // namespace stencil::gui
