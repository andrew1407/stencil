#include "CanvasWidget.hpp"
#include "../../support/motionPrefs.hpp"   // support::motionReduced()
#include "../../support/genie/canvasSlide.hpp"

// Adopting an in-memory picture, and leaving the canvas empty for the idle card.

namespace stencil::gui {

  // Adopt an in-memory image (clipboard paste / generated). Clears the file
  // path and resets lines/history/scale, mirroring a fresh load.
  void CanvasWidget::loadFromImage(const QImage& img, bool keepZoom) {
    if (img.isNull()) return;
    if (gesture.dragging()) cancelGesture();
    ++pictureGen;
    unsetCursor();   // drop the idle "pointing hand" (set while the empty-canvas hint was showing)
    blankPage = false;   // a fresh load is a picture until the owner marks it a blank
    originalImage = img.convertToFormat(QImage::Format_ARGB32);
    rotationQuarters = 0;
    mirrored = false;
    turn = {};
    cropRect = defaultCropRect();
    rebuildCroppedFromOriginal();
    imagePath.clear();
    lines.clear();
    currentLine = core::Line{};
    applyDefaultsToCurrent();
    selectedPoint = -1;
    selectedLineIdx = -1;
    selectedLines.clear();
    continueLineIdx = continueInsertIdx = -1;
    if (!keepZoom) scale = 1.0;
    filterDirty = true;
    resetSteps();
    setFixedSize(QSize(qRound(image.width() * scale),
                       qRound(image.height() * scale)));
    update();
    emit changed();
    emit selectionChanged();
    support::playCanvasArrival(this);
  }

  // Rotation is set before the crop is applied (the crop rect lives in rotated-original space);
  // a zero-width crop falls back to the default centered crop.
  void CanvasWidget::loadFromImage(const QImage& img, const core::CropRect& cropRect,
                                   int rotationQuarters, bool mirrored, const core::Turn& turn) {
    if (img.isNull()) return;
    if (gesture.dragging()) cancelGesture();
    CanvasScene::loadFromImage(img, cropRect, rotationQuarters, mirrored, turn);
    selectedPoint = -1;
    selectedLineIdx = -1;
    selectedLines.clear();
    continueLineIdx = continueInsertIdx = -1;
    scale = 1.0;
    setFixedSize(QSize(qRound(image.width() * scale),
                       qRound(image.height() * scale)));
    update();
    emit changed();
    emit selectionChanged();
    support::playCanvasArrival(this);
  }

  QRect CanvasWidget::idleCardGlobalRect() const {
    if (!image.isNull() || idle.hidden || idle.cardRect().isEmpty()) return {};
    const QRect local = idle.cardRect().toRect();
    return QRect(mapToGlobal(local.topLeft()), local.size());
  }

  void CanvasWidget::setIdleHintHidden(bool on) {
    if (idle.hidden == on) return;
    idle.hidden = on;
    if (on) unsetCursor();
    // Shown once the dust lands: it arrives now, not unseen at the clear (browser canvasLeave.js).
    else if (image.isNull()) idle.arrive();
    else idle.rest();
    update();
  }

  void CanvasWidget::clearImage() {
    if (gesture.dragging()) cancelGesture();
    if (!image.isNull()) support::playCanvasLeave(this);   // photographed before the picture goes
    // Arrives when a picture LEAVES, never on an already-empty editor (browser `idle-arriving`).
    if (!image.isNull() && !support::motionReduced()) idle.arriveSoon([this] { return image.isNull(); });
    // Only a pointer that moves onto the card now lights it (user report).
    if (!image.isNull()) idle.dropHover();
    resetStrokeFx();
    ++pictureGen;
    blankPage = false;
    originalImage = QImage();
    image = untilted = QImage();
    imagePath.clear();
    rotationQuarters = 0;
    mirrored = false;
    turn = {};
    cropRect = core::CropRect{};
    lines.clear();
    currentLine = core::Line{};
    applyDefaultsToCurrent();
    selectedPoint = -1;
    selectedLineIdx = -1;
    selectedLines.clear();
    continueLineIdx = continueInsertIdx = -1;
    scale = 1.0;
    filterDirty = true;
    resetSteps();
    // Release the image-locked fixed size AND actually shrink back: the host scroll area is not
    // widgetResizable, so relaxing the constraints alone keeps the old image's size.
    setMinimumSize(1, 1);
    setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    // The empty size, kept inside a short view (OverlayScrollArea::fitLooseWidget).
    resize(parentWidget() ? baseSize().boundedTo(parentWidget()->size()) : baseSize());
    updateGeometry();
    update();
    emit changed();
    emit selectionChanged();
  }

}  // namespace stencil::gui
