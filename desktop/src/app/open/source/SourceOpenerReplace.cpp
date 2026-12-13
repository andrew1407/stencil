#include "MainWindow.hpp"
#include "ProjectTitleController.hpp"
#include "SourceOpener.hpp"
#include "fileBytes.hpp"
#include "CanvasWidget.hpp"
#include "RemoteSession.hpp"
#include "RemoteSyncController.hpp"
#include "ServerClient.hpp"
#include "../../../support/rowWork.hpp"

#include <QFileInfo>
#include <QPointer>
#include <QTimer>
#include <utility>

// Replacing an open project's picture, and promoting/publishing an incognito canvas.

namespace stencil::gui {

  namespace {
    // A push's landing, run once: by the path that ends it, or a beat after its last callback is
    // dropped unrun (a connection deleted mid-upload answers nothing).
    struct Landing {
      QPointer<QObject> ctx;
      std::function<void()> land;
      void operator()() { if (auto f = std::exchange(land, nullptr)) f(); }
      ~Landing() { if (land && ctx) QTimer::singleShot(0, ctx, std::move(land)); }
    };
  }  // namespace

  // Not a blank or incognito session — there is nothing to keep the same — nor a paired host's
  // project, whose picture only the host replaces (contracts/pair §6a).
  bool SourceOpener::canReplaceActive() const {
    return hooks.canvas()->hasImage() && !hooks.projectHost->incognito
        && (!hooks.projectHost->activeProjectId.isEmpty() || !hooks.remote->session->getLink().address.isEmpty())
        && !pairTarget::hostOwns(hooks.pairing(), hooks.remote->session->getLink().address);
  }

  // Same local id / server link; `rename` adopts the file's name, `keepAnnotations` keeps the
  // lines. Server sessions re-upload the `original`.
  void SourceOpener::replaceProjectImage(const QString& path, bool rename, bool keepAnnotations) {
    if (leaveHostProject()) return openImageHere(path, false);
    const core::Lines kept = keepAnnotations ? hooks.canvas()->allLines() : core::Lines{};
    // loadImage clears lines + provenance and keeps the binding; the rest follows once it is in.
    loadLocalImageReset(path, [this, path, rename, keepAnnotations, kept](bool ok) {
      if (!ok) return;
      if (keepAnnotations && !kept.empty()) hooks.canvas()->setLines(kept);
      if (rename) {
        const QString newName = QFileInfo(path).completeBaseName();
        if (!hooks.remote->session->getLink().address.isEmpty()) {
          hooks.remote->session->getLink().name = newName;
        } else if (Project* pr = hooks.projectHost->findProject(hooks.projectHost->activeProjectId.toStdString())) {
          pr->meta.name = newName.toStdString();
        }
        hooks.projectTitle()->updateProjectTitle();
      }
      // The original upload + version refresh must finish before saveToActiveProject, whose guard
      // reads it.
      QPointer<MainWindow> self(&w);
      auto save = [this, self]() { if (self) hooks.projectHost->saveToActiveProject(); };
      if (!hooks.remote->session->getLink().address.isEmpty())
        replaceServerOriginal(save);
      else
        save();
    });
  }

  // `done` still fires when not server-linked or sync is off. The picture goes first, its hash noted as
  // the one this canvas holds, then the fill: a reload between the two keeps the canvas.
  void SourceOpener::replaceServerOriginal(std::function<void()> done, const QString& blankColor) {
    if (hooks.remote->session->getLink().address.isEmpty() || !hooks.settings->syncToServer) {
      if (done) done();
      return;
    }
    stencil::net::ServerClient* c = hooks.remote->conns() ? hooks.remote->conns()->find(hooks.remote->session->getLink().address) : nullptr;
    if (!c || !hooks.canvas()->hasImage()) {
      if (done) done();
      return;
    }
    QPointer<MainWindow> self(&w);
    // One push at a time: the one in flight owns `pushing` and the version it echoes. The wait is for this
    // project: a link moved on meanwhile (another project opened) gets nothing of this canvas.
    if (hooks.remote->pushing && hooks.remoteSync()) {
      const RemoteLink asked = hooks.remote->session->getLink();
      return hooks.remoteSync()->whenPushIdle([this, self, done, blankColor, asked] {
        if (!self) return;
        const RemoteLink& now = hooks.remote->session->getLink();
        if (now.address != asked.address || now.id != asked.id) {
          if (done) done();
          return;
        }
        replaceServerOriginal(done, blankColor);
      });
    }
    const int width = hooks.canvas()->imageWidth();
    const int height = hooks.canvas()->imageHeight();
    const QString addr = hooks.remote->session->getLink().address;
    const QString id = hooks.remote->session->getLink().id;
    const QImage original = hooks.canvas()->getImage();
    const qint64 key = hooks.canvas()->getOriginalImage().cacheKey();
    hooks.remote->pushing = true;
    const int seq = ++hooks.remote->pushSeq;
    const auto settle = std::make_shared<Landing>();
    settle->ctx = &w;
    settle->land = [this, self, seq, done] {
      if (!self || hooks.tearingDown()) return;
      if (hooks.remote->pushSeq == seq) {
        hooks.remote->pushing = false;
        if (hooks.remoteSync()) hooks.remoteSync()->pushFinished();
      }
      if (done) done();
    };
    // The PNG encode runs on the pool; the link is re-checked once it lands.
    support::runOnPool<QByteArray>(
        &w, [original] { return pngBytes(original); },
        [this, self, addr, id, width, height, key, blankColor, settle](QByteArray bytes) {
          stencil::net::ServerClient* c = hooks.remote->conns() ? hooks.remote->conns()->find(addr) : nullptr;
          if (!self || !c || hooks.remote->session->getLink().id != id) return (*settle)();
          const qint64 before = hooks.remote->session->getLink().version;
          c->uploadFileAsync(id, "original", bytes, "png", width, height, [this, self, c, addr, id, before, key, blankColor, settle](bool uok) {
            if (!self || !uok) return (*settle)();
            c->getProjectAsync(id, [this, self, c, addr, id, before, key, blankColor, settle](bool gok, stencil::net::ServerProject meta,
                                                                                              QJsonObject) {
              if (!self) return;
              const bool held = gok && hooks.remote->session->getLink().id == id;
              if (held) {
                adoptOwnFileVersion(hooks.remote->session->getLink(), before, meta.version);
                hooks.remote->session->noteAdoptedOriginal(meta.originalHash, key);
              }
              if (!held || blankColor.isEmpty()) return (*settle)();
              hooks.remote->session->putMetaAsync(
                  c, addr, id,
                  [c, id, blankColor](qint64 version, std::function<void(bool, qint64, bool)> cb) {
                    c->updateProjectFieldsAsync(id, QJsonObject{{"blankColor", blankColor}}, version, std::move(cb));
                  },
                  {}, [settle](bool, qint64) { (*settle)(); });
            });
          });
        });
  }
}  // namespace stencil::gui
