#pragma once
#include "SessionController.hpp"
#include <QByteArray>
#include <functional>

class QImage;
class QJsonObject;
class QScrollArea;
class QString;
class QWidget;

namespace stencil::net {
  class ConnectionManager;
}

namespace stencil::gui {

  class CanvasWidget;
  class Notifications;
  class ProjectHost;
  class StencilFileSync;
  class UnitsController;
  struct RemoteState;
  struct Settings;

  // Where the open document is kept: the session's view save and restore, the saved servers
  // reconnected at boot, the linked .stencil file's Save As / delete / external change, and the
  // baked result uploaded to a server project.
  class DocumentPersistence {
   public:
    struct Hooks {
      QWidget* window = nullptr;   // the dialogs' parent, the one revealed after a restore
      ProjectHost* projects = nullptr;
      RemoteState* remote = nullptr;
      Settings* settings = nullptr;
      SessionController* session = nullptr;
      UnitsController* units = nullptr;
      std::function<CanvasWidget*()> canvas;
      std::function<QScrollArea*()> scroll;
      std::function<Notifications*()> notify;
      std::function<StencilFileSync*()> fileSync;
      std::function<net::ConnectionManager*()> connections;   // made on first use
      std::function<void()> warnInsecureConnections;
      std::function<void()> syncPageFitControls;
      std::function<double()> savedZoom;
      std::function<void(double)> setZoom;
      std::function<void()> refreshActions;
      std::function<QByteArray()> stencilBytes;   // the project as a .stencil file
      // MainWindow::decodeForCanvas and loadImageWithLayout.
      std::function<void(std::function<QImage()>, std::function<void(const QImage&)>, std::function<void()>)> decode;
      std::function<void(const QImage&, const QJsonObject&, const QByteArray&, const QString&)> loadWithLayout;
    };
    explicit DocumentPersistence(Hooks hooks) : hooks(std::move(hooks)) {}

    SessionController::Gates sessionGates() const;
    void restoreSession();
    // The boot restore is still decoding: the session on disk is still the one it restores.
    bool sessionRestorePending() const;
    // Browser storage.js parity; touches only the active project's view fields.
    void scheduleViewSave();
    void saveActiveProjectView();
    void autoConnectServers();
    void uploadServerResult(std::function<void()> done);
    void saveProjectFileAs();
    void deleteProjectFile();   // delete the linked .stencil file from disk (confirm), then unlink
    void applyStencilExternal(const QByteArray& text, bool merge = false);

   private:
    Hooks hooks;
  };

}  // namespace stencil::gui
