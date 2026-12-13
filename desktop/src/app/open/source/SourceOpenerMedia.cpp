#include "MainWindow.hpp"
#include "SourceOpener.hpp"
#include "PlanAwait.hpp"
#include "fetchGuard.hpp"
#include "fileBytes.hpp"
#include "displayName.hpp"
#include "../../../support/localPath.hpp"
#include "CanvasWidget.hpp"
#include "imageAnchor.hpp"
#include "MediaLoader.hpp"
#include "Notifications.hpp"
#include "DataExportController.hpp"
#include "planExecutor.hpp"
#include "modalChrome.hpp"   // confirmModal — the browser-styled question

#include <QClipboard>
#include <QGuiApplication>
#include <QImage>
#include <QPointer>
#include <QFileInfo>
#include <functional>
#include <memory>

// Loading a source by path or URL, and the .stencil project file.

namespace stencil::gui {

  void SourceOpener::ensureMediaLoader() {
    if (*hooks.mediaLoader) return;
    *hooks.mediaLoader = new MediaLoader(&w);
    QObject::connect(*hooks.mediaLoader, &MediaLoader::loaded, &w,
                     [this](const QImage& image, const QString& localPath) {
                       // A newer load won (a new media load would have cancelled this one, so it was a
                       // file or paste): what this one carried must not reach the next media load.
                       if (hooks.canvas()->pictureGeneration() != hooks.projectHost->docSource.mediaLoad)
                         return dropPendingLoad();
                       onLaunchImageLoaded(image, localPath);
                     });
    QObject::connect(*hooks.mediaLoader, &MediaLoader::failed, &w, [this](const QString& msg) {
      dropPendingLoad();
      hooks.projectHost->docSource.pendingServerTarget.clear();
      ++hooks.projectHost->docSource.loadFailures;
      hooks.notify()->error(msg);
    });
  }

  void SourceOpener::dropPendingLoad() {
    DocumentSource& doc = hooks.projectHost->docSource;
    doc.pendingLaunchLayout.clear();
    doc.pendingLaunchStrict = false;
    doc.pendingLaunchLayoutJson.clear();
    doc.pendingProvSource.clear();
    doc.pendingProvResource.clear();
    doc.pendingCrop = {};
  }

  // A data: source (a browser hand-off, a dragged bitmap) is just another candidate here.
  void SourceOpener::openImageSource(const QString& src, int frame,
                                   const QStringList& fallbacks, bool strict) {
    ensureMediaLoader();
    (*hooks.mediaLoader)->setStrictFetch(strict);
    (*hooks.mediaLoader)->setGifAsVideo(frame > 0);   // a GIF frame the Open Image dialog chose; frame 0 is its still
    hooks.projectHost->docSource.mediaLoad = hooks.canvas()->beginPictureLoad();
    if (fallbacks.isEmpty()) (*hooks.mediaLoader)->load(src, frame);
    else (*hooks.mediaLoader)->loadFirstOf(QStringList{src} + fallbacks, frame);
  }

  // Retained raw bytes so a .stencil bundle embeds the untouched original; cleared on a read
  // failure.
  void SourceOpener::retainSourceFromFile(const QString& path) {
    const QString ext = QFileInfo(path).suffix().toLower();
    QByteArray bytes;
    if (!ext.isEmpty()) readFileBytes(path, bytes);
    hooks.projectHost->docSource.setBytes(bytes, ext);   // empty bytes ⇒ buildStencilBytes re-encodes from pixels
  }

  // §10 openFile: dispatched by extension as /upload does in the console.
  void SourceOpener::chatOpenFileThen(const QString& raw, llm::OpDone done) {
    const QString path = support::expandHomePath(raw);
    if (!QFileInfo::exists(path))
      return done(false, QStringLiteral("openFile: %1 does not exist").arg(path));
    if (path.endsWith(QStringLiteral(".stencil"), Qt::CaseInsensitive)) {
      // Answered once the project is in, so the plan's next action edits it.
      PlanAwait::start(
          w, *hooks.popover,
          [path, done](bool ok, const QString&) {
            done(ok, ok ? QString() : QStringLiteral("openFile: %1 could not be opened").arg(path));
          },
          [&](PlanAwait* await) {
            openProjectFile(path, [guard = QPointer<PlanAwait>(await)](bool ok) {
              if (guard) guard->settle(ok, QString());
            });
          });
      return;
    }
    if (path.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive)) {
      if (!hooks.canvas()->hasImage())
        return done(false, QStringLiteral("openFile: load a picture before applying a layout"));
      applyLayoutFromSource(path);
      return done(true, QString());
    }
    hooks.notify()->info(QStringLiteral("Opening %1").arg(support::shortName(path)));
    chatLoadSourceThen(path, hooks.projectHost->incognito, 0, [done](bool ok, const QString& why) {
      done(ok, ok ? QString() : QStringLiteral("openFile: %1").arg(why));
    });
  }

  // Answered once MediaLoader resolves, so the plan's next action edits the new picture; a load
  // that stalls lapses at the fetch bound and cannot hang the plan.
  void SourceOpener::chatLoadSourceThen(const QString& src, bool incognito, int frame,
                                        llm::OpDone done) {
    ensureMediaLoader();  // before OUR connects, so the canvas adopts first
    PlanAwait::start(
        w, *hooks.popover, std::move(done),
        [&](PlanAwait* await) {
          QObject::connect(*hooks.mediaLoader, &MediaLoader::loaded, await,
                           [await](const QImage&, const QString&) { await->settle(true, QString()); });
          QObject::connect(*hooks.mediaLoader, &MediaLoader::failed, await,
                           [await](const QString& msg) { await->settle(false, msg); });
          openSourceHere(src, frame, incognito);
        },
        net::fetchGuard::fetchTimeoutMs(), false, QStringLiteral("timed out loading %1").arg(src));
  }

  // Ctrl+V: an image on the clipboard wins, else layout JSON text — drawingApp.js :563-591.
  void SourceOpener::pasteImage() {
    if (!hooks.viewerRefusal(true).isEmpty()) return;   // pasted onto a host's project it only views
    const QClipboard* clip = QGuiApplication::clipboard();
    const QImage img = clip->image();
    if (!img.isNull()) {
      // A guest says where it goes first; otherwise it lays over the open project once confirmed.
      const std::optional<pairTarget::Placed> placed = placeNewImage(QString(), false);
      if (!placed) {
        hooks.notify()->info("Image paste canceled");
        return;
      }
      if (!placed->fresh && hooks.canvas()->hasImage()) {
        ConfirmSpec spec;
        spec.title = MainWindow::tr("Replace image");
        spec.message = replaceQuestion(MainWindow::tr("Replace current image with the pasted image?"));
        spec.confirmLabel = MainWindow::tr("Replace");
        spec.confirmIcon = QStringLiteral("refresh");
        QWidget* asker = openImageAsker(&w, spec.flight);
        if (!confirmModal(asker, spec)) {
          hooks.notify()->info("Image paste canceled");  // drawingApp.js:568
          return;
        }
      }
      if (!placed->fresh && loadOverCurrent(img)) {
        hooks.notify()->success("Image pasted from clipboard");
        return;
      }
      hooks.projectHost->docSource.pendingServerTarget = placed->address;
      hooks.projectHost->activeProjectId.clear();  // pasted image is a fresh editor (a new project)
      hooks.canvas()->loadFromImage(img);
      hooks.projectHost->docSource.setBytes({}, {});  // clipboard pixels have no encoded source → re-encode on bundle
      settleArrival();   // a pasted picture has no provenance, and is no blank
      hooks.notify()->success("Image pasted from clipboard");
      hooks.projectHost->adoptCanvasAsLocalProject();
      return;
    }
    hooks.dataExport()->pasteLayout();
  }
}  // namespace stencil::gui
