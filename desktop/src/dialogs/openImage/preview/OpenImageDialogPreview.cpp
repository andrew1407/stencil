#include "OpenImageDialog.hpp"
#include "../../../support/motion/DisintegrateOverlay.hpp"
#include "MediaLoader.hpp"
#include <QGraphicsOpacityEffect>
#include <QPointer>
#include <QPropertyAnimation>
#include <QPixmap>
#include <QSpinBox>
#include <QLabel>
#include <QSlider>
#include <QTabWidget>

namespace stencil::gui {

  // The arriving tab page eases in (the strip's underline slides in step, see
  // UnderlineTabBar.hpp). The veil drops when the play ends, so nothing stays dimmed.
  void OpenImageDialog::fadeInCurrentPage() {
    if (!constructed || measuring || !isVisible() || support::motionReduced()) return;
    QWidget* page = tabs->currentWidget();
    if (!page) return;
    QGraphicsOpacityEffect* veil = veilBehindDust(page);
    auto* fade = new QPropertyAnimation(veil, "opacity", veil);
    fade->setDuration(support::motionMs(180));
    fade->setStartValue(0.0);
    fade->setEndValue(1.0);
    fade->setEasingCurve(QEasingCurve::OutCubic);
    QPointer<QWidget> guard(page);
    QPointer<QGraphicsOpacityEffect> veilGuard(veil);
    connect(fade, &QPropertyAnimation::finished, page, [guard, veilGuard] {
      // however it ended, never left dimmed — but only OUR veil is removed
      if (guard && veilGuard && guard->graphicsEffect() == veilGuard)
        guard->setGraphicsEffect(nullptr);
    });
    fade->start(QAbstractAnimation::DeleteWhenStopped);
  }

  // Decode the current source (image, or the chosen video frame) into the preview.
  void OpenImageDialog::doPreview() {
    const QString src = source();
    if (src.isEmpty()) {
      setHint("Choose a file or paste a URL first.");
      return;
    }
    if (src != previewedSource) scatterPreviewDust();   // out with the old picture
    setHint("Loading…");
    previewedSource = src;
    preview->setGifAsVideo(true);   // a GIF file or link is a video source here (llm-chat.md §14.6)
    preview->load(src, frame->value());
  }

  // Everything DERIVED from a source: the fetch in flight, the decoded pixels, the video
  // it was read as, and the frame row that sized itself to it.
  void OpenImageDialog::dropDerived() {
    if (fetchTimer) fetchTimer->stop();
    teardownScrubPlayer();
    previewImage = QImage();
    frameImage = QImage();
    previewIsVideo = false;
    frameRow->setVisible(false);
  }

  // The typed source has moved on: keep the picture, drop what was derived from it. The Crop CHOICE
  // stays - it belongs to what will be opened - and only its stage goes, with the pixels.
  void OpenImageDialog::stalePreview() {
    dropDerived();
    syncCropStage();
    if (previewLabel->isVisible()) setHint("Preview of the previous URL — press Preview to load this one.");
  }

  void OpenImageDialog::resetPreviewState() {
    previewedSource.clear();
    size.previewCapH = 0;   // a new picture starts from the full box
    dropDerived();
    clearPreviewImage();
    setHint({});
    quickcropRow->setVisible(false);
    // The STAGE goes with the picture it was cut from: left standing, a tab with no source
    // of its own still showed the other tab's cropped image.
    syncCropStage();
    frame->setEnabled(true);
  }





  // The muted status line under the preview: shown only when it has something to
  // say, so an untouched dialog keeps no blank line for it.
  void OpenImageDialog::setHint(const QString& text) {
    previewHint->setText(text);
    previewHint->setVisible(!text.isEmpty());
  }

  // Drop the preview pixmap and its box, and re-fit (a visibility change stales sizeHint).
  void OpenImageDialog::clearPreviewImage() {
    previewLabel->clear();
    previewLabel->setVisible(false);
    scrub.row->setVisible(false);
    fitTabsToCurrentPage();
  }

  void OpenImageDialog::showPreview(const QImage& img, const QString& hint) {
    previewImage = img;
    if (img.isNull()) {
      clearPreviewImage();
      return;
    }
    // source() names the tab's own file/URL — must not replay the arrival on a switch.
    const QString key = source();
    // A departure ALWAYS has an arrival: if the old picture blew away, this one flies in even when
    // the source has been seen before.
    const bool isNew = !key.isEmpty() && (motion.arrivalDue || !motion.animatedSources.contains(key));
    const QSize box = previewFitBox();
    const QPixmap shot = QPixmap::fromImage(img).scaled(
        box.width(), box.height(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    previewLabel->setPixmap(shot);
    // While cropping, the STAGE is the picture — showing the label too would show it twice.
    previewLabel->setVisible(!cropStage);
    scrub.row->setVisible(previewIsVideo);   // a player's bar, exactly as wide as the frame
    if (previewIsVideo)
      scrub.row->setFixedWidth(cropStage ? cropStage->paintedRect().width() : shot.width());
    setHint(hint);
    if (isNew) {
      motion.animatedSources.insert(key);
      motion.arrivalDue = false;
      gatherPreviewDust(shot);
    }
    // A scrubbed frame must reach the crop stage too, or it keeps cropping the old one.
    if (cropStage) cropStage->setOriginal(previewImage);
    if (!motion.restoring) cacheTabPreview(key, hint);   // a restore must not re-key the cache
    fitTabsToCurrentPage();
  }

  // The seeked frame IS the preview for a video — there is no second source to pick.
  void OpenImageDialog::updateVideoPreview() {
    showPreview(frameImage, QString());   // no size line here; the browser has none
  }

}

