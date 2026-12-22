#include "SharedState.hpp"
#include "../../support/rowWork.hpp"
#include "DocumentPersistence.hpp"
#include "MediaLoader.hpp"   // decodeCappedFile
#include <QComboBox>
#include <QScrollArea>
#include <QScrollBar>
#include "naturalPage.hpp"
#include "windowMotion.hpp"
#include "fileBytes.hpp"
#include "stamps.hpp"
#include "CanvasWidget.hpp"
#include "Notifications.hpp"
#include "RemoteSession.hpp"
#include "ServerClient.hpp"
#include "ProjectHost.hpp"
#include "RemoteState.hpp"
#include "UnitsController.hpp"
#include "fileStore.hpp"
#include <utility>

// Session and per-project view persistence, and the server auto-connect on boot.

namespace stencil::gui {

  // Incognito covers the incognito editor's own state (a desktop-only widening of the browser
  // rule), never other projects.
  SessionController::Gates DocumentPersistence::sessionGates() const {
    return {hooks.projects->incognito,
            !hooks.remote->session->getLink().address.isEmpty() && !hooks.settings->syncToServer,
            !hooks.projects->activeProjectId.isEmpty(),
            hooks.canvas() && hooks.canvas()->hasImage()};
  }

  // The picture decodes on the pool and lands as it was left, with no arrival; the page and draw
  // mode are set at once. A first show that came meanwhile waits for it (showEvent).
  void DocumentPersistence::restoreSession() {
    auto sess = fileStore::loadSession();
    if (!sess) return;
    if (sess->lines.empty() && sess->imagePath.isEmpty()) return;
    {
      QSignalBlocker b(hooks.units->pageSize);
      const int idx = hooks.units->pageSize->findData(sess->pageSize);
      if (idx >= 0) hooks.units->pageSize->setCurrentIndex(idx);
    }
    hooks.settings->pageFit = sess->pageFit;
    hooks.settings->pageAnchor = sess->pageAnchor;
    hooks.syncPageFitControls();
    // The filter/tint never carries over a relaunch; saveSessionNow still writes it and .stencil
    // files round-trip it.
    hooks.canvas()->setDrawMode(sess->drawMode == "rect"
                             ? CanvasWidget::DrawMode::RECT
                             : CanvasWidget::DrawMode::LINE);
    const auto reveal = [this] {
      if (!hooks.projects->docSource.revealHeld) return;
      hooks.projects->docSource.revealHeld = false;
      fadeInWindow(hooks.window);
    };
    const Session s = *sess;
    const auto land = [this, s, reveal](const QImage& decoded) {
      const core::PageSize page = naturalPageCm(s.pageSize, s.customPageWidth, s.customPageHeight);
      hooks.canvas()->setPageCm(page.width, page.height);
      hooks.canvas()->restore(s.imagePath, s.lines, s.scale, s.cropRect, s.rotationQuarters, decoded, s.mirrored,
                              s.imageTurn);
      // Re-bind so removing that project empties the editor instead of orphaning its picture.
      if (!s.activeProjectId.isEmpty() && hooks.projects->findProject(s.activeProjectId.toStdString())) {
        hooks.projects->activeProjectId = s.activeProjectId;
        fileStore::markProjectOpened(s.activeProjectId, nowMs());   // coming back to it is opening it
      }
      // Guarded: a restoring setZoom would re-persist itself and pop a stray "Saved" toast on
      // launch.
      hooks.session->setRestoring(true);
      hooks.setZoom(s.scale);
      hooks.session->setRestoring(false);
      hooks.refreshActions();
      reveal();
    };
    if (s.imagePath.isEmpty()) return land(QImage());
    const QString path = s.imagePath;
    hooks.decode([path] { return decodeCappedFile(path); }, land, reveal);   // the shared decode cap
    hooks.projects->docSource.sessionLoad = hooks.canvas()->pictureGeneration();
  }

  // Until the boot restore lands, the session on disk is the one it is restoring.
  bool DocumentPersistence::sessionRestorePending() const {
    return hooks.projects->docSource.sessionLoad != 0 && hooks.canvas()->pictureGeneration() == hooks.projects->docSource.sessionLoad;
  }

  // Browser parity: storage.js's debounced scroll/zoom listener — a drag-pan ends in one save, not
  // one per pixel.
  void DocumentPersistence::scheduleViewSave() { hooks.session->scheduleViewSave(sessionGates()); }

  // Touches only the view fields and never bumps the Dock "recent" list.
  void DocumentPersistence::saveActiveProjectView() {
    if (!SessionController::wantsViewWrite(sessionGates(), hooks.session->getRestoring())) return;
    Project* pr = hooks.projects->findProject(hooks.projects->activeProjectId.toStdString());
    QScrollArea* scroll = hooks.scroll();
    if (!pr || !hooks.canvas() || !scroll) return;
    const double zoom = hooks.savedZoom();
    const int left = scroll->horizontalScrollBar()->value();
    const int top = scroll->verticalScrollBar()->value();
    if (!SessionController::viewMoved(zoom, left, top, pr->zoomScale, pr->scrollLeft,
                                      pr->scrollTop))
      return;
    pr->zoomScale = zoom;
    pr->scrollLeft = left;
    pr->scrollTop = top;
    SharedState::instance().saveProjects(hooks.window);
    // Browser parity: storage.save() flashes "Saved" on this path too.
    hooks.notify()->success(QStringLiteral("Saved"));
  }

  void DocumentPersistence::autoConnectServers() {
    if (!stencil::net::connectionStore::getAutoConnect()) return;
    const QVector<stencil::net::SavedServer> saved =
        stencil::net::connectionStore::loadSavedServers();
    if (saved.isEmpty()) return;
    stencil::net::ConnectionManager* mgr = hooks.connections();
    auto left = std::make_shared<int>(saved.size());
    for (const auto& srv : saved) {
      // A proven admin credential mints straight away instead of a doomed /projects probe.
      mgr->connectToAsync(
          srv.url, srv.token,
          [this, url = srv.url, left](bool ok, QString) {
            // One toast per address: a count says nothing about which server to check.
            if (!ok) hooks.notify()->info(QString("Couldn't reach %1").arg(url));
            if (--*left == 0) hooks.warnInsecureConnections();
          },
          stencil::net::ServerClient::kindFromTag(srv.kind));
    }
  }

  namespace {
    // `done` runs exactly once: on the path that finishes, or when the last callback holding it
    // is dropped unrun (a client deleted mid-upload, a window gone).
    struct Settle {
      explicit Settle(std::function<void()> fn) : fn(std::move(fn)) {}
      Settle(const Settle&) = delete;   // a copy's destructor would settle it early
      Settle& operator=(const Settle&) = delete;
      ~Settle() { (*this)(); }
      void operator()() { if (fn) std::exchange(fn, {})(); }
      std::function<void()> fn;
    };
  }  // namespace

  // The canvas is copied here; the full-size render and its PNG encode run on the pool.
  void DocumentPersistence::uploadServerResult(std::function<void()> finished) {
    const auto done = [settle = std::make_shared<Settle>(std::move(finished))] { (*settle)(); };
    const QString addr = hooks.remote->session->getLink().address;
    const QString id = hooks.remote->session->getLink().id;
    if (!hooks.remote->conns() || !hooks.remote->conns()->find(addr) || !hooks.canvas()->hasImage() || !hooks.settings->syncToServer) {
      done();
      return;
    }
    const int width = hooks.canvas()->imageWidth();
    const int height = hooks.canvas()->imageHeight();
    const std::shared_ptr<CanvasScene> scene = hooks.canvas()->renderCopy();
    QPointer<QWidget> self(hooks.window);
    support::runOnPool<QByteArray>(
        hooks.window, [scene] { return pngBytes(scene->renderToImage(true)); },
        [this, self, addr, id, width, height, done](QByteArray bytes) {
          stencil::net::ServerClient* c = hooks.remote->conns() ? hooks.remote->conns()->find(addr) : nullptr;
          if (!c) { done(); return; }
          const qint64 before = hooks.remote->session->getLink().version;
          c->uploadFileAsync(id, "result", bytes, "png", width, height, [this, self, c, addr, id, before, done](bool ok) {
            if (!self || !ok) { done(); return; }
            c->getProjectAsync(id, [this, self, addr, id, before, done](bool gok, stencil::net::ServerProject meta,
                                                                        QJsonObject) {
              if (self && gok && hooks.remote->session->getLink().address == addr &&
                  hooks.remote->session->getLink().id == id)
                adoptOwnFileVersion(hooks.remote->session->getLink(), before, meta.version);
              done();
            });
          });
        });
  }
}  // namespace stencil::gui
