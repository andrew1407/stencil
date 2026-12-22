#include "CanvasWidget.hpp"

// Loading, rotating, flipping, tilting and cropping the picture this canvas shows: the scene's edit, then the view
// resized to it, the selection dropped and the owner told.

namespace stencil::gui {

  bool CanvasWidget::loadImage(const QString& path, const QImage& decoded) {
    if (decoded.isNull()) return false;
    if (gesture.dragging()) cancelGesture();
    ++pictureGen;
    originalImage = decoded;
    imagePath = path;
    rotationQuarters = 0;
    mirrored = false;
    turn = {};
    // Auto-crop from the center to the page aspect (cut the surplus sides). The
    // original is kept; image shows only this region.
    cropRect = defaultCropRect();
    rebuildCroppedFromOriginal();
    lines.clear();
    clearHoverCache();
    currentLine = core::Line{};
    applyDefaultsToCurrent();
    selectedPoint = -1;
    selectedLineIdx = -1;
    selectedLines.clear();
    continueLineIdx = continueInsertIdx = -1;
    filterDirty = true;    // new image -> rebuild filter cache
    resetSteps();
    setFixedSize(QSize(qRound(image.width() * scale),
                       qRound(image.height() * scale)));
    update();
    emit changed();
    emit selectionChanged();
    return true;
  }

  void CanvasWidget::rotateImage(bool clockwise) {
    if (originalImage.isNull()) return;
    if (gesture.dragging()) cancelGesture();
    CanvasScene::rotateImage(clockwise);
    keepLineSelection();
    continueLineIdx = continueInsertIdx = -1;
    setFixedSize(QSize(qRound(image.width() * scale),
                       qRound(image.height() * scale)));
    update();
    emit changed();
    emit selectionChanged();
  }

  void CanvasWidget::flipImage() {
    if (originalImage.isNull()) return;
    if (gesture.dragging()) cancelGesture();
    CanvasScene::flipImage();
    keepLineSelection();
    continueLineIdx = continueInsertIdx = -1;
    update();
    emit changed();
    emit selectionChanged();
  }

  double CanvasWidget::tiltImage(double degrees, std::optional<core::Point> at, bool burst) {
    if (gesture.dragging()) cancelGesture();
    const double applied = CanvasScene::tiltImage(degrees, at, !burst);
    if (applied == 0.0) return 0.0;
    clearHoverCache();
    update();
    emit selectionChanged();
    if (burst) scheduleEditCommit();
    else emit changed();
    return applied;
  }

  // Only the widget's size follows the copy (a turn swaps it); a picture closed meanwhile keeps its own.
  void CanvasWidget::previewEdit(std::shared_ptr<CanvasScene> copy) {
    if (!copy && !editPreview) return;
    editPreview = image.isNull() ? nullptr : std::move(copy);
    setScale(scale);
  }

  void CanvasWidget::applyCrop(const core::CropRect& rect, bool recalc) {
    if (originalImage.isNull()) return;
    if (gesture.dragging()) cancelGesture();
    const size_t before = lines.size();
    CanvasScene::applyCrop(rect, recalc);
    if (lines.size() != before) { selectedLineIdx = -1; selectedLines.clear(); }
    keepLineSelection();
    continueLineIdx = continueInsertIdx = -1;
    setFixedSize(QSize(qRound(image.width() * scale),
                       qRound(image.height() * scale)));
    update();
    emit changed();
    emit selectionChanged();
  }

  void CanvasWidget::restore(const QString& path, const core::Lines& lines,
                             double scale, const core::CropRect& cropRect,
                             int rotationQuarters, const QImage& decoded, bool mirrored, const core::Turn& turn) {
    if (gesture.dragging()) cancelGesture();
    resetStrokeFx();
    this->scale = scale > 0 ? scale : 1.0;
    CanvasScene::restore(path, lines, cropRect, rotationQuarters, decoded, mirrored, turn);
    clearHoverCache();
    selectedPoint = -1;
    selectedLineIdx = -1;
    selectedLines.clear();
    continueLineIdx = continueInsertIdx = -1;
    if (!image.isNull()) {
      setFixedSize(QSize(qRound(image.width() * this->scale),
                         qRound(image.height() * this->scale)));
    }
    update();
    emit changed();
    emit selectionChanged();
  }

}  // namespace stencil::gui
