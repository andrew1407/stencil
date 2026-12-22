#include "CanvasWidget.hpp"

// The lines the canvas holds (a peer's with their crop and turn), a committed filter pick and the
// zoom it shows them at; the look they are drawn with is the scene's (scene/CanvasScene.cpp).

namespace stencil::gui {

  void CanvasWidget::setLines(const core::Lines& lines) {
    commitLines(lines);
    resetSteps();   // a fresh document: the stack starts here
  }

  // A scripted or planned edit lands here instead: the user's undo stack survives and the
  // change becomes one step on it, where setLines drops the stack on the floor.
  void CanvasWidget::commitLines(const core::Lines& lines, bool restyled) {
    if (restyled) {   // a line edit on every line at once, refused where line edits are
      if (compareReadOnly() || lines.size() != this->lines.size()) return;
      this->lines = lines;
      commitHistory();
      update();
      emit selectionChanged();
      return;
    }
    if (gesture.dragging()) cancelGesture();
    resetStrokeFx();
    this->lines = lines;
    clearHoverCache();   // indices are meaningless against the new set
    currentLine = core::Line{};
    applyDefaultsToCurrent();
    selectedPoint = -1;
    selectedLineIdx = -1;
    selectedLines.clear();
    continueLineIdx = continueInsertIdx = -1;
    commitHistory();   // pushes the snapshot and emits changed()
    update();
    emit selectionChanged();
  }

  bool CanvasWidget::commitLayout(const core::Lines& lines, const core::CropRect& crop, int quarters, int mirrored,
                                  const core::Turn* turn) {
    if (gesture.dragging()) cancelGesture();
    resetStrokeFx();
    const bool rebuilt = CanvasScene::commitLayout(lines, crop, quarters, mirrored, turn);
    clearHoverCache();
    selectedPoint = -1;
    selectedLineIdx = -1;
    selectedLines.clear();
    continueLineIdx = continueInsertIdx = -1;
    if (rebuilt) setFixedSize(QSize(qRound(image.width() * scale), qRound(image.height() * scale)));
    update();
    emit changed();
    emit selectionChanged();
    if (rebuilt) emit fitRequested();
    return rebuilt;
  }

  bool CanvasWidget::commitFilter(const QString& mode, const QColor& tint) {
    const bool stepped = CanvasScene::commitFilter(mode, tint);
    if (stepped) emit changed();
    return stepped;
  }

  void CanvasWidget::setScale(double scale) {
    this->scale = scale;
    if (!image.isNull()) {
      const QImage& shown = editPreview ? editPreview->getImage() : image;   // a previewed turn's size
      setFixedSize(QSize(qRound(shown.width() * this->scale), qRound(shown.height() * this->scale)));
    }
    update();
  }

}  // namespace stencil::gui
