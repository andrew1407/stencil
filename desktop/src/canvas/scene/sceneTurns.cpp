#include "CanvasScene.hpp"

// The document's turns: a quarter turn, a left-right flip and the image turn (tilt), each with the lines
// following — browser twin model.js rotateImage / flipImage / turnImage.

namespace stencil::gui {

  void CanvasScene::rotateImage(bool clockwise) {
    if (originalImage.isNull()) return;
    // The lines turn inside the old crop box, the window follows into the turned space.
    const core::EditTurn turned = core::rotateEditQuarter(lines, cropRect, rotationQuarters, originalImage.width(),
                                                          originalImage.height(), clockwise);
    cropRect = turned.crop;
    rotationQuarters = turned.quarters;
    turn = core::turnQuarter(turn, clockwise);
    rebuildCroppedFromOriginal();
    currentLine = core::Line{};
    applyDefaultsToCurrent();
    pushStep();   // a turn is one undo step, as the browser's
  }

  void CanvasScene::flipImage() {
    if (originalImage.isNull()) return;
    const core::EditTurn flipped = core::mirrorEdit(lines, cropRect, rotationQuarters, originalImage.width(),
                                                    originalImage.height());
    cropRect = flipped.crop;
    rotationQuarters = flipped.quarters;
    mirrored = !mirrored;
    turn = core::turnMirror(turn);
    rebuildCroppedFromOriginal();
    currentLine = core::Line{};
    applyDefaultsToCurrent();
    pushStep();
  }

  double CanvasScene::tiltImage(double degrees, std::optional<core::Point> at, bool step) {
    if (originalImage.isNull() || image.isNull()) return 0.0;
    const double w = image.width(), h = image.height();
    const core::Point p = at.value_or(core::Point{w / 2.0, h / 2.0});
    const double applied = core::turnEdit(lines, turn, degrees, p.x, p.y, w, h);
    if (applied == 0.0) return 0.0;
    rebuildCroppedFromOriginal(true);
    if (step) pushStep();
    sceneChanged();
    return applied;
  }

}  // namespace stencil::gui
