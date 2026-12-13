#include "MainWindow.hpp"
#include "ProjectTitleController.hpp"
#include "SourceOpener.hpp"
#include "ServerClient.hpp"
#include "Notifications.hpp"
#include "naturalPage.hpp"
#include "fileBytes.hpp"
#include "MediaLoader.hpp"   // decodeCappedFile
#include "OpenImageDialog.hpp"
#include "CanvasWidget.hpp"
#include "IncognitoOverlay.hpp"
#include "launchOptions.hpp"
#include "../../../support/modal/imageAnchor.hpp"

#include <QApplication>

#include <QFileInfo>
#include <memory>

// Opening an image: the open dialog and the here/new-window/preview entry points.

namespace stencil::gui {

  // Load a local file as a fresh image, clearing any source/resource provenance. The decode and the
  // byte re-read run on the pool; `done` hears whether the picture went in.
  void SourceOpener::loadLocalImageReset(const QString& path, std::function<void(bool)> done) {
    const QString ext = QFileInfo(path).suffix().toLower();
    auto bytes = std::make_shared<QByteArray>();
    auto tooLarge = std::make_shared<bool>(false);
    hooks.decodeForCanvas(
        [path, ext, bytes, tooLarge] {
          if (!ext.isEmpty()) readFileBytes(path, *bytes);
          return decodeCappedFile(path, tooLarge.get());   // the shared decode cap, as every other open
        },
        [this, path, ext, bytes, tooLarge, done](const QImage& decoded) {
          const core::PageSize page = naturalPageCm(hooks.pageSizeValue(),
                                                    hooks.settings->customPageWidth,
                                                    hooks.settings->customPageHeight);
          hooks.canvas()->setPageCm(page.width, page.height);
          if (!hooks.canvas()->loadImage(path, decoded)) {
            hooks.notify()->error(*tooLarge ? imageTooLargeMessage() : QStringLiteral("Failed to load image"));
            hooks.projectHost->docSource.pendingServerTarget.clear();   // or a later load is filed there unasked
            if (done) done(false);
            return;
          }
          hooks.projectHost->docSource.setBytes(*bytes, ext);   // untouched file bytes ⇒ a lossless .stencil bundle
          hooks.projectHost->docSource.setOrigin({}, {});   // a local file has no provenance, and is no blank
          hooks.refreshActions();
          if (done) done(true);
        },
        [done] { if (done) done(false); });
  }

  // The unified Open dialog (browser openImageModal.js): file, URL, or a NEW BLANK canvas.
  void SourceOpener::openImageDialog(bool startBlank) {
    // The crop page, as before the fit: the fit moves page readouts only, never a new picture's size.
    const auto px = core::defaultBlankSizePx(core::pageDimensions(hooks.pageSizeValue().toStdString(), hooks.canvas()->imageWidth(),
                                                                  hooks.canvas()->imageHeight(), hooks.settings->customPageWidth,
                                                                  hooks.settings->customPageHeight));
    // Over a window already raised on the editor (Projects' Blank image), or macOS opens it behind that one.
    QWidget* over = QApplication::activeModalWidget();
    OpenImageDialog dlg(over ? over : &w, canReplaceActive(), px.width, px.height, startBlank,
                        hooks.settings->pageSize);
    const QStringList targets = offerTargets(dlg);
    hooks.projectHost->docSource.pendingServerTarget.clear();
    // Raised by neither toolbar half nor the idle card: the canvas stands in for the opener.
    if (!hooks.popover->hasDialogOrigin()) hooks.popover->setDialogOriginRect(canvasAnchorRect(&w));
    QPointer<MainWindow> self(&w);
    // Over another window the toolbar lies under it: the close goes back to what raised it (user report).
    if (!over)
      hooks.popover->setDialogCloseRect([self](bool opened) {   // an accept always opened an image
        return opened ? openImageAnchorRect(self.data()) : QRect();
      });
    // Asked over this dialog, which stays up when it is declined (browser create-blank; user report).
    QString blankTo;
    dlg.setBlankGate([this, &dlg, over, &blankTo] {
      const std::optional<pairTarget::Placed> placed = placeNewImage(QString(), false, &dlg);
      if (!placed || (!placed->fresh && hooks.canvas()->hasImage() && !confirmReplaceWithBlank(&dlg, over))) return false;
      blankTo = placed->address;
      return true;
    });
    if (hooks.execMaybePopover(dlg, nullptr) != QDialog::Accepted) return;
    if (dlg.getOutcome() == OpenImageDialog::Outcome::BLANK) {
      createBlankImage(dlg.blankColor(), dlg.blankWidth(), dlg.blankHeight(), blankTo);
      return;
    }
    const QString src = dlg.source();
    if (src.isEmpty()) return;
    const OpenImageDialog::Outcome outcome = dlg.getOutcome();
    // Consumed by adoptCanvasAsLocalProject once the image lands; a new window has no session to hand it to.
    if (outcome == OpenImageDialog::Outcome::HERE) {
      const auto placed = dlg.getIncognito() ? std::optional<pairTarget::Placed>(pairTarget::Placed{})
                                             : placeNewImage(dlg.serverTarget(), !targets.isEmpty());
      if (!placed) return;
      hooks.projectHost->docSource.pendingServerTarget = placed->address;
    }

    // Preview path: adopt the pixels the dialog already decoded (no re-download/seek) and honour its Crop toggle.
    // Replace keeps its own in-place path; no preview falls back to the async resolve.
    const QImage previewed = dlg.previewedImage();
    if (!previewed.isNull() &&
        (outcome == OpenImageDialog::Outcome::HERE ||
         outcome == OpenImageDialog::Outcome::NEW_WINDOW)) {
      const bool localFile = !dlg.isUrl() && !dlg.isVideo() && QFileInfo(src).exists();
      if (outcome == OpenImageDialog::Outcome::NEW_WINDOW) {
        // The fresh window re-resolves the same source and applies the same page-aspect crop.
        openSourceInNewWindow(src, dlg.getFrame(), dlg.getIncognito(), /*fallbacks=*/{},
                              /*strict=*/false, /*hasPreview=*/true, dlg.cropToPage(), dlg.getCropLandscape(),
                              dlg.getCropPageSize(), dlg.cropRect());
        return;
      }
      openPreviewedImageHere(previewed, localFile ? src : QString(),
                             dlg.isUrl() ? src : QString(), dlg.getIncognito(),
                             dlg.cropToPage(), dlg.getCropLandscape(), dlg.getCropPageSize(),
                             dlg.cropRect());
      return;
    }

    if (dlg.isUrl() || dlg.isVideo()) {
      if (outcome == OpenImageDialog::Outcome::NEW_WINDOW)
        openSourceInNewWindow(src, dlg.getFrame(), dlg.getIncognito());
      else
        openSourceHere(src, dlg.getFrame(), dlg.getIncognito());
      return;
    }
    if (outcome == OpenImageDialog::Outcome::NEW_WINDOW) {
      openImageInNewWindow(src, dlg.getIncognito());
    } else if (outcome == OpenImageDialog::Outcome::REPLACE) {
      replaceProjectImage(src, dlg.getRename(), dlg.keepAnnotations());
    } else {
      openImageHere(src, dlg.getIncognito());
    }
  }

  // A guest's picker names its host and starts on it; a pairing's address is never a server.
  QStringList SourceOpener::offerTargets(OpenImageDialog& dlg) {
    const QStringList targets = hooks.remote->conns() && !hooks.projectHost->incognito
                                    ? pairTarget::targetUrls(hooks.pairing(), hooks.remote->conns()->urls()) : QStringList();
    QStringList labels;
    for (const QString& u : targets) labels << pairTarget::targetLabel(hooks.pairing(), u);
    const std::optional<pairTarget::Host> host = pairTarget::joinedHost(hooks.pairing());
    if (!targets.isEmpty()) dlg.setServerTargets(targets, labels, host && targets.contains(host->address) ? host->address : QString());
    return targets;
  }

  // "Open here" for a URL / local video: openImageHere's reset, but loaded via the async MediaLoader path.
  void SourceOpener::openSourceHere(const QString& src, int frame, bool incognito,
                                  const QStringList& fallbacks, bool strict) {
    freshEditorIn(incognito);
    openImageSource(src, frame, fallbacks, strict || strictSources);  // async; failure is reported by MediaLoader
  }

  // "Open in new window" for a URL / local video: the source and quick-crop ride the launch options;
  // MediaLoader validates + reports in that window.
  void SourceOpener::openSourceInNewWindow(const QString& src, int frame, bool incognito,
                                         const QStringList& fallbacks, bool strict, bool hasPreview,
                                         bool cropToPage, bool cropLandscape,
                                         const QString& cropPage,
                                         const core::CropRect& cropRect) {
    auto* win = new MainWindow(nullptr, /*restoreLast=*/false);
    win->setAttribute(Qt::WA_DeleteOnClose);
    win->show();
    LaunchOptions opts;
    opts.src = src;
    opts.srcFallbacks = fallbacks;
    opts.srcFromLink = strict;   // a page's choice in this window stays one in the next
    opts.frame = frame;
    opts.incognito = incognito;
    // crop OFF ⇒ the whole frame (skip the default page-aspect auto-crop), matching "Open here".
    if (hasPreview) {
      opts.hasCropOverride = true;
      opts.cropToPage = cropToPage;
      opts.cropLandscape = cropLandscape;
      opts.cropPage = cropPage;
      // What the user DRAGGED rides along, so the new window shows the same box rather
      // than re-centring one (browser twin: openOpts()'s crop reaches openImageNewTab).
      opts.cropX = cropRect.x;
      opts.cropY = cropRect.y;
      opts.cropW = cropRect.width;
      opts.cropH = cropRect.height;
    }
    win->applyLaunchOptions(opts);
  }

  // Adopt the pixels the dialog already decoded, honouring its quick-crop; then the shared onLaunchImageLoaded adoption.
  void SourceOpener::openPreviewedImageHere(const QImage& image, const QString& localPath,
                                          const QString& provSource, bool incognito,
                                          bool cropToPage, bool cropLandscape,
                                          const QString& cropPage,
                                          const core::CropRect& cropRect) {
    freshEditorIn(incognito);
    // Never the default page-aspect auto-crop: what was previewed is what opens.
    if (cropToPage)
      hooks.projectHost->docSource.pendingCrop = {QuickCropOpts::Mode::PAGE, cropLandscape, cropPage, cropRect};
    else
      hooks.projectHost->docSource.pendingCrop = QuickCropOpts::none();
    hooks.projectHost->docSource.pendingProvSource = provSource;
    onLaunchImageLoaded(image, localPath);
  }

  void SourceOpener::openImage() { openImageDialog(/*startBlank=*/false); }
  void SourceOpener::settleArrival(const QString& fill, const QString& source, const QString& resource) {
    hooks.projectHost->docSource.setOrigin(source, resource, fill);
    if (!fill.isEmpty()) {
      hooks.canvas()->setBlankPage(true);   // compare views keep a blank's fill + tint (a load cleared it)
    }
    hooks.refreshActions();
    // The Blank swatch just showed: its toolbar row may wrap, so the view settles before the fit and the dust measure it.
    if (!fill.isEmpty())
      for (int i = 0; i < 2; ++i) QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    hooks.fitToWindow();   // BEFORE the dust measures it (browser settle.js), or a wide page's cloud fills the viewport
    hooks.playImageArrival();   // a new picture assembles, a blank like any other
  }

}  // namespace stencil::gui
