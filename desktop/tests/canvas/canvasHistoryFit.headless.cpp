// The page fit frames a load's own crop: crop cuts the picture to the page's aspect, every other fit
// keeps all of it. A fit change re-frames a crop still at its default (EditorView::onPageFitChanged
// hands the step on screen back, marked with the old fit) and pushes no step; an undo step framed
// for another fit comes back re-framed to the one on screen. Browser twin: model.js reframe.
#include "CanvasWidget.hpp"

#include <QImage>
#include <cmath>
#include <cstdio>

#include "../support/check.hpp"

using stencil::gui::CanvasWidget;
namespace core = stencil::core;

namespace {
  // The step on screen, as framed for `fit`, handed back after the fit moved to `to`.
  void switchFit(CanvasWidget& canvas, const char* from, const char* to) {
    core::EditorMemento framed = canvas.memento();
    framed.pageFit = from;
    canvas.setPageFit(QString::fromLatin1(to));
    canvas.takeHistoryStep(framed);
  }
  bool near(double a, double b) { return std::abs(a - b) < 0.01; }
}  // namespace

void fitCases() {
  std::printf("page fit:\n");
  QImage square(460, 460, QImage::Format_RGB32);
  square.fill(Qt::white);
  CanvasWidget canvas;
  canvas.setPageCm(29.7, 42.0);   // A3: √2
  canvas.loadFromImage(square, core::CropRect{}, 0);
  const core::CropRect cut = canvas.getCropRect();
  check(near(cut.width, 460 * 29.7 / 42.0) && cut.height == 460 && near(cut.x, (460 - cut.width) / 2),
        "under crop a square loads cut to the page's aspect, centred");
  canvas.setPageFit("placePortrait");
  canvas.loadFromImage(square, core::CropRect{}, 0);
  check(canvas.getCropRect().width == 460 && canvas.imageWidth() == 460, "under a place fit it loads whole");

  canvas.setPageFit("crop");
  canvas.loadFromImage(square, core::CropRect{}, 0);
  core::Line line;
  line.points = {{100, 100}, {200, 300}};
  canvas.commitLines({line});
  const int steps = canvas.historySize();
  const double cutX = canvas.getCropRect().x;
  switchFit(canvas, "crop", "fitPortrait");
  check(canvas.getCropRect().width == 460 && canvas.imageWidth() == 460, "a fit change shows the whole picture");
  check(near(canvas.getLines()[0].points[0].x, 100 + cutX), "…its lines kept on the same spot of it");
  check(canvas.historySize() == steps, "…and pushes no undo step: a fit is not an edit");
  canvas.undo();
  check(canvas.getLines().empty() && canvas.getCropRect().width == 460,
        "undo brings the step before back re-framed to the fit on screen");
  canvas.redo();
  switchFit(canvas, "fitPortrait", "crop");
  check(near(canvas.getCropRect().width, cut.width) && near(canvas.getLines()[0].points[0].x, 100),
        "back to crop cuts it again, the line back where it was drawn");

  canvas.applyCrop(core::CropRect{10, 10, 290, 390}, /*recalc=*/false);
  switchFit(canvas, "crop", "placeLandscape");
  check(canvas.getCropRect().x == 10 && canvas.getCropRect().width == 290, "a hand-made crop stays under any fit");
}
