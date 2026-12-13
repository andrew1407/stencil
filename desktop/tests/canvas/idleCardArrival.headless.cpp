// The idle card's arrival owed and never played (canvas/overlay/idleCardMotion): a clear hides the card under its
// dust, a picture loads before the dust lands, and the next clear, under motion off, must show the card at rest.
#include "CanvasWidget.hpp"
#include "motionPrefs.hpp"

#include <QApplication>
#include <QImage>
#include <QSet>

#include "../support/check.hpp"

using stencil::gui::CanvasWidget;
namespace sp = stencil::support;

namespace {
  QImage paint(CanvasWidget& canvas) {
    QImage out(canvas.size(), QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::magenta);
    canvas.render(&out);
    return out;
  }

  void load(CanvasWidget& canvas) {
    QImage picture(300, 200, QImage::Format_ARGB32);
    picture.fill(QColor(40, 120, 200));
    canvas.loadFromImage(picture, stencil::core::CropRect{0, 0, 300, 200}, 0);
  }

  // More than a flat page: the card's face, rim and words.
  bool showsACard(const QImage& shot) {
    QSet<QRgb> inks;
    for (int y = 0; y < shot.height(); ++y)
      for (int x = 0; x < shot.width(); ++x) inks.insert(shot.pixel(x, y));
    return inks.size() > 8;
  }
}  // namespace

int main(int argc, char** argv) {
  qunsetenv("STENCIL_NO_ANIM");
  QApplication app(argc, argv);
  // A picture loaded and cleared with motion off: the card at rest, the canvas the size the scenes below leave it.
  sp::setMotionMode(sp::MotionMode::NONE);
  CanvasWidget plain;
  load(plain);
  plain.clearImage();
  QCoreApplication::processEvents();
  const QImage resting = paint(plain);
  check(showsACard(resting), "an emptied editor shows the idle card");

  sp::setMotionMode(sp::MotionMode::TRANSITION);
  CanvasWidget canvas;
  load(canvas);
  canvas.setIdleHintHidden(true);   // the clear's dust holds the card
  canvas.clearImage();
  QCoreApplication::processEvents();   // the arrival's own turn finds it held
  load(canvas);
  canvas.setIdleHintHidden(false);     // the dust lands over a picture: no arrival plays
  sp::setMotionMode(sp::MotionMode::NONE);
  canvas.clearImage();
  QCoreApplication::processEvents();
  check(paint(canvas) == resting, "the next clear, motion off, shows the card at rest");

  sp::setMotionMode(sp::MotionMode::TRANSITION);
  load(canvas);
  canvas.clearImage();                 // held out of sight for its arrival…
  sp::setMotionMode(sp::MotionMode::NONE);
  QCoreApplication::processEvents();   // …which motion, turned off meanwhile, never plays
  check(paint(canvas) == resting, "an arrival motion turned off before it played leaves the card at rest");
  std::printf("\n%s (%d failure%s)\n", failures ? "FAILURE" : "SUCCESS", failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
