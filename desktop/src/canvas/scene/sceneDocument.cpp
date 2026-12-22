#include "CanvasScene.hpp"
#include "imageTurn.hpp"

// The document's own edits — load, restore, crop, the lines and their undo steps (the turns: sceneTurns.cpp) — with no
// view to resize and no one to tell; CanvasWidget's same-named edits wrap these.

namespace stencil::gui {

  core::CropRect CanvasScene::defaultCropRect(const QString& fit) const {
    if (originalImage.isNull()) return {};
    // The crop lives in the rotated image's space, so shape it to those dims.
    const QSize rot = model::turnedSize(originalImage.size(), rotationQuarters);
    const double iw = rot.width();
    const double ih = rot.height();
    if ((fit.isEmpty() ? pageFit : fit) != QLatin1String("crop")) return core::CropRect{0, 0, iw, ih};
    const double aspect =
        core::cropAspect(pageWidthCm, pageHeightCm, core::isLandscapeOrientation(iw, ih));
    return core::centeredCrop(iw, ih, aspect);
  }

  // `turnOnly`: only the turn moved, so the kept crop under it is re-turned (a render copy keeps none).
  void CanvasScene::rebuildCroppedFromOriginal(bool turnOnly) {
    if (turnOnly && !untilted.isNull()) {
      image = model::tilt(untilted, turn);
      filterDirty = true;
      return;
    }
    if (originalImage.isNull()) {
      image = untilted = QImage();
      return;
    }
    const QImage source = mirrored ? model::mirror(originalImage) : originalImage;
    if (cropRect.width <= 0) {
      image = model::turn(source, rotationQuarters);
    } else {
      const QRect r(qRound(cropRect.x), qRound(cropRect.y),
                    qRound(cropRect.width), qRound(cropRect.height));
      image = model::turnAndCrop(source, rotationQuarters, r);
    }
    untilted = image;
    image = model::tilt(untilted, turn);
    filterDirty = true;
  }

  void CanvasScene::loadFromImage(const QImage& img, const core::CropRect& cropRect,
                                  int rotationQuarters, bool mirrored, const core::Turn& turn) {
    if (img.isNull()) return;
    ++pictureGen;
    blankPage = false;   // a fresh load is a picture until the owner marks it a blank
    originalImage = img.convertToFormat(QImage::Format_ARGB32);
    this->rotationQuarters = ((rotationQuarters % 4) + 4) % 4;  // before defaultCropRect/rebuild
    this->mirrored = mirrored;
    this->turn = turn;
    this->cropRect = cropRect.width > 0 ? cropRect : defaultCropRect();
    rebuildCroppedFromOriginal();
    imagePath.clear();
    lines.clear();
    currentLine = core::Line{};
    applyDefaultsToCurrent();
    filterDirty = true;
    resetSteps();
  }

  void CanvasScene::restore(const QString& path, const core::Lines& lines,
                            const core::CropRect& cropRect, int rotationQuarters,
                            const QImage& decoded, bool mirrored, const core::Turn& turn) {
    ++pictureGen;
    if (!path.isEmpty() && !decoded.isNull()) {
      blankPage = false;   // the owner re-marks reopened blanks after restore
      originalImage = decoded;
      imagePath = path;
      // Rotation must be set before defaultCropRect / rebuild read it.
      this->rotationQuarters = ((rotationQuarters % 4) + 4) % 4;
      this->mirrored = mirrored;
      this->turn = turn;
      // Re-apply the stored crop, or default-crop sessions saved before
      // cropping existed (cropRect.width == 0).
      this->cropRect = cropRect.width > 0 ? cropRect : defaultCropRect();
      rebuildCroppedFromOriginal();
    }
    this->lines = lines;
    currentLine = core::Line{};
    applyDefaultsToCurrent();
    filterDirty = true;
    resetSteps();
  }

  void CanvasScene::applyCrop(const core::CropRect& rect, bool recalc) {
    if (originalImage.isNull()) return;
    // Snap to integer pixels within the rotated original (the crop's pixel space).
    const QSize rot = model::turnedSize(originalImage.size(), rotationQuarters);
    const core::CropRect nr = core::snapCropRect(rect, rot.width(), rot.height());

    if (recalc && cropRect.width > 0) {
      const core::CropChange ch = core::cropChange(cropRect, nr);
      if (ch.orientationChanged)
        lines.clear();  // the caller confirms this with the user first
      else if (ch.scale != 1.0)
        core::scaleLinePoints(lines, ch.scale);
    }
    cropRect = nr;
    rebuildCroppedFromOriginal();
    currentLine = core::Line{};
    applyDefaultsToCurrent();
    // A user or plan crop is an undo step; the crop a load places (no recalc) starts the stack.
    if (recalc) pushStep();
    else resetSteps();
  }

  void CanvasScene::setLines(const core::Lines& lines) {
    commitLines(lines);
    resetSteps();   // a fresh document: the stack starts here
  }

  void CanvasScene::commitLines(const core::Lines& lines) {
    this->lines = lines;
    currentLine = core::Line{};
    applyDefaultsToCurrent();
    pushStep();
  }

  bool CanvasScene::commitLayout(const core::Lines& lines, const core::CropRect& crop, int quarters, int mirrored,
                                 const core::Turn* turn) {
    core::EditorMemento step = memento();
    step.lines = lines;
    step.crop = crop;
    step.quarters = ((quarters % 4) + 4) % 4;
    if (mirrored >= 0) step.mirrored = mirrored != 0;
    if (turn) step.turn = *turn;
    const bool rebuilt = restoreMemento(std::move(step));
    pushStep();
    return rebuilt;
  }

  core::EditorMemento CanvasScene::memento() const {
    return {lines, true, cropRect, rotationQuarters, mirrored, turn, imageFilter.toStdString(),
            filterColor.name(QColor::HexRgb).toStdString(), pageFit.toStdString()};
  }

  bool CanvasScene::reframe(const QString& fromFit) {
    if (originalImage.isNull() || cropRect.width <= 0) return false;
    const core::CropRect was = defaultCropRect(fromFit), next = defaultCropRect();
    const auto same = [](const core::CropRect& a, const core::CropRect& b) {
      return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
    };
    if (!same(cropRect, was) || same(cropRect, next)) return false;
    for (core::Line& line : lines)
      for (core::Point& p : line.points) { p.x += cropRect.x - next.x; p.y += cropRect.y - next.y; }
    cropRect = next;
    rebuildCroppedFromOriginal();
    return true;
  }

  void CanvasScene::pushStep() {
    history.push(memento());
    stepFilter = imageFilter;
    stepTint = filterColor;
  }

  void CanvasScene::resetSteps() {
    history.reset(memento());
    stepFilter = imageFilter;
    stepTint = filterColor;
  }

  // Not const: the step is moved into restoreMemento, never copied a second time.
  bool CanvasScene::undo() {
    std::optional<core::EditorMemento> step = history.undo();
    if (step) restoreMemento(std::move(*step));
    return step.has_value();
  }

  bool CanvasScene::redo() {
    std::optional<core::EditorMemento> step = history.redo();
    if (step) restoreMemento(std::move(*step));
    return step.has_value();
  }

  // The rebuild is the one a crop runs, from the original: no decode. Browser twin: restoreView. A
  // step without a filter leaves the one on screen.
  bool CanvasScene::restoreMemento(core::EditorMemento m) {
    lines = std::move(m.lines);
    currentLine = core::Line{};
    applyDefaultsToCurrent();
    if (!m.filter.empty()) {
      const QString mode = QString::fromStdString(m.filter);
      const QColor tint = m.filterColor.empty() ? filterColor : QColor(QString::fromStdString(m.filterColor));
      if (mode != imageFilter || tint.name() != filterColor.name()) setImageFilter(mode, tint);
    }
    stepFilter = imageFilter;
    stepTint = filterColor;
    const core::CropRect& c = cropRect;
    const bool sameTurn = m.turn.degrees == turn.degrees && m.turn.dx == turn.dx && m.turn.dy == turn.dy;
    const bool sameCrop = m.quarters == rotationQuarters && m.mirrored == mirrored && m.crop.x == c.x &&
                          m.crop.y == c.y && m.crop.width == c.width && m.crop.height == c.height;
    const bool sameView = sameCrop && sameTurn;
    // A step framed for another fit comes back re-framed to the one on screen: a fit is not an edit.
    const QString framedFor = QString::fromStdString(m.pageFit);
    const auto refit = [&] { return !framedFor.isEmpty() && framedFor != pageFit && reframe(framedFor); };
    if (!m.hasView || originalImage.isNull() || sameView) return refit();
    rotationQuarters = m.quarters;
    mirrored = m.mirrored;
    turn = m.turn;
    cropRect = m.crop;
    rebuildCroppedFromOriginal(sameCrop);
    refit();
    return true;
  }

}  // namespace stencil::gui
