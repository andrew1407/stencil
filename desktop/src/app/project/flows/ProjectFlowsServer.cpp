#include "EditorView.hpp"
#include "MediaLoader.hpp"
#include "PairTarget.hpp"
#include "PairController.hpp"
#include "MainWindow.hpp"
#include "../../../support/control/reveal/controlReveal.hpp"
#include "ProjectFlows.hpp"
#include "ChatSessionController.hpp"
#include "mainWindowShared.hpp"
#include "naturalPage.hpp"
#include "displayName.hpp"
#include "CanvasWidget.hpp"
#include "Notifications.hpp"
#include "RemoteSession.hpp"
#include "RemoteSyncController.hpp"
#include "ServerClient.hpp"
#include "lineUnion.hpp"

#include <QLabel>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLineEdit>

#include <optional>

// Opening a server-stored project.

namespace stencil::gui {

  namespace {
    // A peer's new picture keeps the view only at the same size and off the fit; else it refits
    // (browser settleView), where a silent load left it at 100%.
    void loadKeepingView(ProjectWindow& w, bool silent, const QImage& img, const QJsonObject& layout) {
      const EditorView::ViewAnchor view = w.parts.view.viewAnchor();
      const QSize was(w.canvas->imageWidth(), w.canvas->imageHeight());
      const bool newPicture = !img.isNull() && w.canvas->hasImage();
      if (!img.isNull()) w.loadImageWithLayout(img, layout);
      if (!silent || !newPicture) return;
      if (view.fit || was != QSize(w.canvas->imageWidth(), w.canvas->imageHeight())) w.fitToWindow();
      else w.parts.view.restoreAnchor(view);
    }
  }  // namespace

  // A peer's edit that left the original alone lands in place as one undo step, a new crop or
  // turn rebuilt from the picture already held. False only for a layout with no crop.
  bool ProjectFlows::applyServerLayoutInPlace(const QJsonObject& layout) {
    int lw = 0, lh = 0, rot = 0;
    bool mirrored = false;
    core::CropRect crop;
    core::Turn turn;
    const core::Lines lines = fileStore::parseLayoutJson(layout, lw, lh, &crop, &rot, &mirrored, &turn);
    if (crop.width <= 0) return false;
    const core::CropRect cur = w.canvas->getCropRect();
    const core::Turn& now = w.canvas->getImageTurn();
    const bool sameTurn = turn.degrees == now.degrees && turn.dx == now.dx && turn.dy == now.dy;
    const bool sameView = ((rot % 4) + 4) % 4 == w.canvas->getRotationQuarters() && sameTurn &&
                          mirrored == w.canvas->getMirrored() && crop.x == cur.x &&
                          crop.y == cur.y && crop.width == cur.width && crop.height == cur.height;
    adoptServerLayoutMeta(layout);
    const core::PageSize page =
        naturalPageCm(w.pageSizeValue(), w.settings.customPageWidth, w.settings.customPageHeight);
    w.canvas->setPageCm(page.width, page.height);
    QString filter, tint;
    parseLayoutFilter(layout, w.settings.filterColor, filter, tint);
    w.applyTintColor(QColor(tint), /*asUndoStep=*/false);   // the peer's step carries it
    w.applyImageFilter(filter, false);
    // A filter-only edit is its own step, or undoing a later stroke would hand it back; a
    // result upload over the same layout pushes none.
    if (!sameView) w.canvas->commitLayout(lines, crop, rot, mirrored, &turn);
    else if (!model::sameLines(lines, w.canvas->allLines())) w.canvas->commitLines(lines);
    else w.canvas->commitFilter(filter, w.tools.filterColorValue);
    return true;
  }

  // Mirrors the browser projectsModal openRemote(). Async chain: getProject →
  // downloadFile("original") → fetchUrlBytes(source) on empty → decode (pool) → adopt.
  void ProjectFlows::openServerProject(const QString& serverUrl, const QString& id, bool silent,
                                     bool link, qint64 version) {
    if (!w.remote.conns()) return;
    stencil::net::ServerClient* c = w.remote.session->requireClient(serverUrl);
    if (!c || (silent && w.remote.reloading)) return;
    // Loading emits changed(); the flag stops it being pushed straight back. Async-in-flight: the
    // shared clearer's destructor resets it once the last continuation is gone.
    w.remote.reloading = true;
    const int seq = ++w.remote.reloadSeq;
    auto reloadGuard = std::shared_ptr<void>(nullptr, [this, self = QPointer<QWidget>(w.window), seq](void*) {
      if (self && w.remote.reloadSeq == seq) w.remote.reloading = false;
    });
    // Lines drawn while a reload of this same project is in flight are merged into what lands.
    const bool sameProject = silent && link && w.remote.session->address() == serverUrl &&
                             w.remote.session->id() == id;
    auto editsSince = [this, sameProject, before = w.canvas->allLines()] {
      const core::Lines now = w.canvas->allLines();
      return sameProject && !model::sameLines(now, before) ? std::make_optional(now) : std::nullopt;
    };
    QPointer<QWidget> self(w.window);
    const ServerOpen open{serverUrl, id, silent, link, version, seq};
    c->getProjectAsync(id, [this, self, c, open, reloadGuard, editsSince](
                               bool ok, stencil::net::ServerProject meta, QJsonObject layout) {
      if (!self) return;
      if (!ok) {
        w.notify->error(QString("Could not open server project — %1").arg(c->lastError()));
        return;
      }
      // A null image is the layout-only path: the picture on the canvas IS the server's.
      auto adopt = [this, self, open, meta, layout, reloadGuard](QImage img, std::optional<core::Lines> local) {
        if (!self || w.remote.reloadSeq != open.seq || (open.silent && open.link && w.remote.session->id() != open.id)) return;   // a newer open, or the editor left it
        loadKeepingView(w, open.silent, img, layout);
        if (local) {
          const model::LineUnion merged = model::unionLines(w.canvas->allLines(), *local);
          if (merged.lines.size() != w.canvas->allLines().size()) w.canvas->commitLines(merged.lines);
        }
        adoptServerProject(open, meta, !img.isNull());
        // The merged local edit is the reload's last change; it goes out like any other edit.
        if (local && w.remote.reloadSeq == open.seq) {
          w.remote.reloading = false;
          w.remoteSync->scheduleRemotePush();
        }
      };
      const bool sameOriginal = open.silent && open.link && w.remote.session->address() == open.serverUrl &&
          w.remote.session->id() == open.id && w.canvas->hasImage() &&
          w.remote.session->isAdoptedOriginal(meta.originalHash, w.canvas->getOriginalImage().cacheKey());
      if (std::optional<core::Lines> local = editsSince(); sameOriginal && applyServerLayoutInPlace(layout)) {
        adopt(QImage(), std::move(local));
        return;
      }
      auto decode = [this, adopt, editsSince](QByteArray bytes) {
        w.decodeForCanvas(
            [bytes] { return decodeCapped(bytes); },
            [this, adopt, editsSince](const QImage& img) {
              if (img.isNull()) {
                w.notify->error("Server image could not be decoded");
                return;
              }
              adopt(img, editsSince());
            });
      };
      c->downloadFileAsync(open.id, "original", [this, self, c, meta, decode, reloadGuard](bool dok, QByteArray bytes) {
        if (!self) return;
        if (dok && !bytes.isEmpty()) {
          decode(bytes);
          return;
        }
        // No stored bytes (an extension-added project records only the web URL): fetch that
        // source. Qt Network has no CORS limit.
        fetchUrlBytesAsync(w.window, meta.source, [this, self, c, decode, reloadGuard](QByteArray b) {
          if (!self) return;
          if (b.isEmpty()) {
            w.notify->error(QString("Could not download image — %1").arg(c->lastError()));
            return;
          }
          decode(b);
        });
      });
    });
  }

  void ProjectFlows::adoptServerProject(const ServerOpen& open, const stencil::net::ServerProject& meta, bool newOriginal) {
    const QString& serverUrl = open.serverUrl;
    const QString& id = open.id;
    const bool silent = open.silent, link = open.link;
    host.docSource.setOrigin(meta.source, meta.resource, meta.blankColor);  // the blank fill too, so the recolour control tracks it
    w.canvas->setBlankPage(!host.docSource.blankColor.isEmpty());
    // Opens adopt the content only (browser copyServerProjectToIncognito); a host's own project, reloaded
    // through its pair address by a guest's edit, stays its local project (its bin and saves name it).
    if (!(w.pairing && w.pairing->hostsAt(serverUrl))) host.activeProjectId.clear();
    if (link) {
      w.remote.session->getLink().bind(serverUrl, id, meta.name, meta.color, meta.version);
      if (newOriginal)
        w.remote.session->noteAdoptedOriginal(meta.originalHash, w.canvas->getOriginalImage().cacheKey());
      if (open.version > 0) w.remoteSync->onRemoteProjectEvent(id, open.version, false);   // the link's version, if newer
    } else {
      w.remote.session->getLink().unbind();
      w.remoteSync->stopRemotePoll();
    }
    host.filterDirty = false;   // we just adopted the server/project filter
    w.refreshActions();
    // Fit on open (browser switchToProject); skipped for a silent live-poll reload, dust
    // arrival included — a peer's stroke is an edit, not an image appearing.
    if (!silent) {
      w.fitToWindow();
      w.playImageArrival();
    }
    if (link) w.remoteSync->startRemotePoll();   // live co-edit: watch for peer changes
    // Chat persistence (§12): a linked, user-initiated open pulls the server-stored chat;
    // silent reloads must not stomp it.
    if (link && !silent && w.settings.saveChatsWithProject) restoreServerChat(open);
    if (!silent)
      w.notify->success(QString("Opened \"%1\" from %2")
                           .arg(support::shortName(meta.name.isEmpty() ? QStringLiteral("Untitled") : meta.name),
                                pairTarget::hostBadgeLabel(w.pairing.get(), serverUrl)));
  }

  void ProjectFlows::restoreServerChat(const ServerOpen& open) {
    QPointer<QWidget> self(w.window);
    if (auto* cc = w.remote.conns() ? w.remote.conns()->find(open.serverUrl) : nullptr) {
      cc->downloadFileAsync(open.id, QStringLiteral("chat"), [this, self](bool cok, QByteArray data) {
        if (!self) return;
        w.chatSession->restoreChatFromDoc(cok ? QJsonDocument::fromJson(data).object() : QJsonObject());
      });
    } else {
      w.chatSession->restoreChatFromDoc(QJsonObject());
    }
  }

}  // namespace stencil::gui
