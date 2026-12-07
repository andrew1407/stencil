#include "MainWindow.hpp"
#include "ProjectTitleController.hpp"
#include "SourceOpener.hpp"
#include "naturalPage.hpp"
#include "CanvasWidget.hpp"
#include "IncognitoOverlay.hpp"
#include "launchOptions.hpp"
#include "Notifications.hpp"
#include "RemoteSession.hpp"
#include "../../../support/modal/imageAnchor.hpp"

#include <QCoreApplication>
#include <QImageReader>

// Local-file opens, blank-page creation and the crop dialog.

namespace stencil::gui {

  // Browser newEditor: persist the current content first (unless incognito), then a fresh editor in the requested mode.
  void SourceOpener::freshEditorIn(bool incognito) {
    leaveHostProject();
    keepWhatIsOpen();
    // Drop the project binding and adopt the incognito mode directly, signals blocked so the toggle slot doesn't fire.
    hooks.projectHost->activeProjectId.clear();
    if (hooks.projectHost->incognito != incognito) {
      hooks.projectHost->incognito = incognito;
      hooks.overlays->incognito->setActive(incognito);
      hooks.acts->incognito->blockSignals(true);
      hooks.acts->incognito->setChecked(incognito);
      hooks.acts->incognito->blockSignals(false);
      hooks.projectTitle()->updateProjectTitle();
    }
  }

  void SourceOpener::keepWhatIsOpen() {
    if (hooks.projectHost->incognito) return;
    if (!hooks.projectHost->activeProjectId.isEmpty()) hooks.projectHost->saveToActiveProject();
    else hooks.saveSessionNow();
  }

  void SourceOpener::openImageHere(const QString& path, bool incognito) {
    freshEditorIn(incognito);
    loadLocalImageReset(path, [this](bool ok) {
      if (!ok) return;
      hooks.fitToWindow();   // before the arrival measures it, as a blank's is
      hooks.playImageArrival();
      hooks.projectHost->adoptCanvasAsLocalProject();
    });
  }

  // A fresh window (the browser's "open in new tab"), via the launch path (--src/--incognito).
  void SourceOpener::openImageInNewWindow(const QString& path, bool incognito) {
    // The new window's async launch cannot report a failure back, so validate up front and report on THIS window.
    if (!QImageReader(path).canRead()) {
      hooks.notify()->error("Failed to load image");
      return;
    }
    auto* win = new MainWindow(nullptr, /*restoreLast=*/false);
    win->setAttribute(Qt::WA_DeleteOnClose);
    win->show();
    LaunchOptions opts;
    opts.src = path;
    opts.incognito = incognito;
    win->applyLaunchOptions(opts);
  }

  // The Replace question over the Open dialog still up: out of the canvas when that dialog stands on the
  // editor, out of the press when it was raised over another window (Projects' Blank image).
  QString SourceOpener::replaceQuestion(const QString& question) const {
    if (!hooks.canvas()->hasImage() || hooks.remote->session->getLink().address.isEmpty()) return question;
    return question + QLatin1Char(' ') + MainWindow::tr("Everyone sharing this project will see the new image.");
  }

  bool SourceOpener::confirmReplaceWithBlank(QWidget* dialog, bool overWindow) {
    ConfirmSpec spec;
    spec.title = MainWindow::tr("Replace image");
    spec.message = replaceQuestion(MainWindow::tr("Replace the current image with a new blank image?"));
    spec.confirmLabel = MainWindow::tr("Replace");
    spec.confirmIcon = QStringLiteral("refresh");
    if (!overWindow) spec.flight = openImageConfirmFlight(&w);
    return confirmModal(dialog, spec);
  }

  // No confirmation: a modal is something an op-plan cannot answer.
  void SourceOpener::createBlankImage(const QColor& color, int width, int height, const QString& address) {
    // A blank's colour IS the page: a leftover filter would repaint the fill, so start clean.
    if (hooks.settings->imageFilter != QLatin1String("none")) hooks.applyImageFilter("none", /*asUndoStep=*/false);
    const core::PageSize page = naturalPageCm(hooks.pageSizeValue(),
                                              hooks.settings->customPageWidth,
                                              hooks.settings->customPageHeight);
    hooks.canvas()->setPageCm(page.width, page.height);
    // loadFromImage crops to the page aspect, so shape the fill that way here: the toast
    // then states the size the blank keeps, and no pixel is filled to be cropped off.
    const core::CropRect fit = core::centeredCrop(
        width, height, core::cropAspect(page.width, page.height, core::isAlbumOrientation(width, height)));
    const int fw = qMax(1, qRound(fit.width));
    const int fh = qMax(1, qRound(fit.height));
    QImage img(fw, fh, QImage::Format_RGB32);
    img.fill(color);
    if (address.isEmpty() && loadOverCurrent(img, color.name())) {
      hooks.notify()->success(QString("Blank %1×%2 image created").arg(fw).arg(fh));
      return;
    }
    hooks.projectHost->docSource.pendingServerTarget = address;
    hooks.projectHost->activeProjectId.clear();  // a new blank is a fresh editor, not the old project
    hooks.canvas()->loadFromImage(img);
    hooks.projectHost->docSource.setBytes({}, {});  // synthetic blank → re-encode from pixels on bundle
    hooks.projectHost->docSource.currentSource.clear();  // a generated blank image has no provenance
    hooks.projectHost->docSource.currentResource.clear();
    hooks.projectHost->docSource.blankColor = color.name();  // mark this session as a (recolourable) blank of this fill
    hooks.canvas()->setBlankPage(true); // compare views keep a blank's fill + tint
    hooks.refreshActions();
    // The Blank swatch just showed: its toolbar row may wrap, so the view settles before the fit and the dust measure it.
    for (int i = 0; i < 2; ++i) QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    hooks.fitToWindow();   // BEFORE the dust measures it (browser settle.js), or a wide page's cloud fills the viewport
    hooks.playImageArrival();   // a blank is an image appearing, so it assembles like any other
    hooks.notify()->success(QString("Blank %1×%2 image created").arg(fw).arg(fh));
    hooks.projectHost->adoptCanvasAsLocalProject();  // persist so it appears in Projects (browser parity)
  }
}  // namespace stencil::gui
