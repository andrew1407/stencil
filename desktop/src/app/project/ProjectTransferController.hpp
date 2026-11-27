#pragma once
#include <QByteArray>
#include <QString>
#include <functional>
#include <string>
#include <vector>
#include "fileStore.hpp"      // stencil::gui::Project + Settings + fileStore::LayoutMeta
#include "ProjectsStore.hpp"  // core::ProjectsStore

namespace stencil::net {
  class ConnectionManager;
  class ServerClient;
}

namespace stencil::gui {

  class CanvasWidget;
  class Notifications;

  // Local <-> server transfer service, no MainWindow back-pointer: session/UI reach through Hooks.
  // Mirrors the browser's move/copyProjectToServer and moveProjectToLocal/copyServerProjectToLocal.
  class ProjectTransferController {
   public:
    struct Hooks {
      std::function<stencil::net::ConnectionManager*()> connections;
      std::function<Project*(const std::string& id)> findProject;
      std::function<fileStore::LayoutMeta()> currentLayoutMeta;
      // Async HTTP fallback for extension-added projects that store only a web URL; empty bytes on
      // failure.
      std::function<void(const QString& url, std::function<void(QByteArray)> done)> fetchUrlBytes;
      std::function<QString()> activeProjectId;
      std::function<QString()> remoteAddress;
      std::function<QString()> remoteId;
      // A move relinked the open local project to a fresh server project.
      std::function<void(const QString& serverUrl, const QString& newId, const QString& name,
                         const QString& color, qint64 version)> relinkActiveToServer;
      // `animate` is true when a picture really lands, false for a rebind; `then` runs once it is in
      // (or could not be).
      std::function<void(const QString& id, bool animate, std::function<void()> then)> loadProjectIntoCanvas;
      std::function<void()> afterChange;  // refreshActions + refreshDockMenu
      // A paired guest's own local project now stands for `newId` on `serverUrl` (Save to host), in
      // memory only: a pair address is never saved, and the project outlives the pairing (contracts/pair §7).
      std::function<void(const QString& localId, const QString& serverUrl, const QString& newId)> keptLinked = {};
      // Why nothing may be written to `serverUrl` ('' = it may): a viewer guest's host (contracts/pair §6b).
      std::function<QString(const QString& serverUrl)> refusal = {};
    };

    ProjectTransferController(Notifications* notify, CanvasWidget* canvas, const Settings* settings,
                              core::ProjectsStore* store, std::vector<Project>* projectList,
                              Hooks hooks);

    // `keepLocal`: the local project stays too (a paired guest's Save to host).
    void moveLocalProjectToServer(const QString& serverUrl, const QString& id, bool keepLocal = false);
    void copyLocalProjectToServer(const QString& serverUrl, const QString& id, const QString& name);
    void moveServerProjectToLocal(const QString& serverUrl, const QString& id);
    void makeLocalCopyOfServerProject(const QString& serverUrl, const QString& id, const QString& name);
    // Reports (ok, newLocalId) via `done`.
    void importServerProjectToLocal(const QString& serverUrl, const QString& id,
                                    bool removeFromServer, const QString& name,
                                    std::function<void(bool ok, QString newId)> done = {});

   private:
    // nullptr on a miss, after notifying.
    stencil::net::ServerClient* requireClient(const QString& url);
    // True, after saying why, when `url` takes no write from this window; before any request.
    bool refused(const QString& url);
    // What a local project uploads, read (and for the open one encoded) on the pool; `done` hears
    // it only when it could be read, never once the canvas is gone.
    struct Original {
      QByteArray bytes;
      QString ext = QStringLiteral("png");
      int w = 0;
      int h = 0;
    };
    void localProjectOriginal(const Project& pr, std::function<void(const Original&)> done);
    // Reports (ok, newId, newVersion) via `done`.
    void createServerFromLocal(stencil::net::ServerClient* c, const Project& pr, const QString& name,
                               const QByteArray& bytes, const QString& ext, int w, int h,
                               std::function<void(bool ok, QString newId, qint64 newVersion)> done);

    Notifications* notify;
    CanvasWidget* canvas;
    const Settings* settings;
    core::ProjectsStore* store;
    std::vector<Project>* projectList;
    Hooks h;
  };

}  // namespace stencil::gui
