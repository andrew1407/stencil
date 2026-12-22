// The image tilt on the canvas: the picture turned last, at its own size and transparent where it
// uncovers, the lines turning along and stopping at the edge, one undo step a tilt (or a wheel run),
// the quarter turn and flip carrying it, and the `imageTurn` wire form. Browser twin:
// browser/tests/core/image/turnImageEdit.test.js; geometry corpus common/fixtures/geometry/turn.json.
#include "CanvasWidget.hpp"
#include "fileStore.hpp"
#include "imageOps.hpp"

#include <QApplication>
#include <QElapsedTimer>
#include <QImage>
#include <QWheelEvent>
#include <cmath>
#include <cstdio>

#include "../support/check.hpp"

using namespace stencil::gui;
using stencil::core::Point;
using stencil::core::Turn;

namespace {
  bool near(double a, double b) { return std::fabs(a - b) < 1e-6; }
  bool same(const Turn& a, const Turn& b) { return near(a.degrees, b.degrees) && near(a.dx, b.dx) && near(a.dy, b.dy); }

  void place(CanvasWidget& c, std::vector<Point> pts) {
    stencil::core::Line line;
    line.points = std::move(pts);
    c.commitLines({line});
  }

  void wheel(CanvasWidget& c, QPoint at, int ticks) {
    for (int i = 0; i < ticks; ++i) {
      QWheelEvent e(QPointF(at), QPointF(c.mapToGlobal(at)), QPoint(), QPoint(0, -120), Qt::NoButton,
                    Qt::ControlModifier | Qt::AltModifier, Qt::NoScrollPhase, false);
      QCoreApplication::sendEvent(&c, &e);
    }
  }

  void settle(int ms) {
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
  }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  CanvasWidget c;
  QImage img(400, 300, QImage::Format_ARGB32);
  img.fill(Qt::gray);
  c.loadFromImage(img, stencil::core::CropRect{0, 0, 400, 300}, 0);
  c.resize(c.imageWidth(), c.imageHeight());

  std::printf("a tilt about the centre:\n");
  place(c, {{200, 150}, {260, 150}});
  const int before = c.historyStep();
  check(near(c.tiltImage(30), 30), "all 30° applied");
  check(same(c.getImageTurn(), Turn{30, 0, 0}), "the turn is 30° with no shift");
  const auto& pts = c.getLines()[0].points;
  check(near(pts[0].x, 200) && near(pts[1].x, 200 + 60 * std::cos(M_PI / 6)) && near(pts[1].y, 150 + 60 * std::sin(M_PI / 6)),
        "the lines turn about the centre with the picture");
  check(c.imageWidth() == 400 && c.imageHeight() == 300, "the picture keeps its size");
  check(c.getImage().pixelColor(0, 0).alpha() == 0 && c.getImage().pixelColor(200, 150).alpha() == 255,
        "a corner it uncovered is transparent, the middle opaque");
  check(c.renderToImage(QStringLiteral("current")).pixelColor(0, 0).alpha() == 0, "the export carries the tilt");
  check(c.historyStep() == before + 1, "one undo step");
  const QImage tiltedPixels = c.getImage();

  std::printf("undo and redo:\n");
  c.undo();
  check(same(c.getImageTurn(), Turn{}) && near(c.getLines()[0].points[1].x, 260), "undo puts the picture and the lines back");
  check(c.getImage().pixelColor(0, 0).alpha() == 255, "…and the corner");
  c.redo();
  check(same(c.getImageTurn(), Turn{30, 0, 0}), "redo turns it again");
  check(c.getImage() == tiltedPixels, "…to the very pixels the forward tilt drew");
  c.undo();
  check(c.getImage() == img, "undo off the cached crop gives back the untilted pixels");
  c.redo();

  std::printf("about a pivot, then a quarter turn, a flip and a crop:\n");
  c.commitLines({});
  c.tiltImage(-30);
  const Point pivot{100, 100};
  c.tiltImage(20, pivot);
  const Turn tilted = c.getImageTurn();
  check(near(tilted.degrees, 20) && !near(tilted.dx, 0), "a pivot off the centre shifts the picture");
  c.rotateImage(true);
  check(same(c.getImageTurn(), Turn{20, -tilted.dy, tilted.dx}), "a clockwise quarter turn turns the shift");
  c.flipImage();
  check(same(c.getImageTurn(), Turn{-20, tilted.dy, tilted.dx}), "a flip mirrors the angle and the x shift");
  const Turn kept = c.getImageTurn();
  c.applyCrop(stencil::core::CropRect{10, 10, 200, 200}, true);
  check(same(c.getImageTurn(), kept), "a crop keeps the turn");

  std::printf("the edge stops it:\n");
  c.loadFromImage(img, stencil::core::CropRect{0, 0, 400, 300}, 0);
  place(c, {{200, 150}, {390, 290}});
  const double stopped = c.tiltImage(30);
  check(stopped > 0 && stopped < 30 && near(c.getImageTurn().degrees, stopped), "the angle stops short of 30°");
  check(near(c.getLines()[0].points[1].y, 300), "where the point meets the bottom edge");

  std::printf("a wheel run with no selection tilts the image as one step:\n");
  c.loadFromImage(img, stencil::core::CropRect{0, 0, 400, 300}, 0);
  place(c, {{150, 150}, {250, 150}});
  c.deselect();
  const int runFrom = c.historyStep();
  wheel(c, QPoint(200, 150), 2);
  check(near(c.getImageTurn().degrees, 6), "two ticks tilt it 6° about the cursor");
  settle(1000);
  check(c.historyStep() == runFrom + 1, "the run commits one undo step");

  std::printf("a tilt run over a large picture turns the crop once, as the RGBA kernel does:\n");
  QImage big(1200, 900, QImage::Format_ARGB32);
  for (int y = 0; y < big.height(); ++y)
    for (int x = 0; x < big.width(); ++x) big.setPixelColor(x, y, QColor(x % 256, y % 256, (x * y) % 256, (x + y) % 256));
  const stencil::core::CropRect crop{50, 40, 1000, 800};
  c.loadFromImage(big, crop, 1, true);
  c.tiltImage(10);
  c.tiltImage(-3, Point{100, 700});
  CanvasWidget flat;
  flat.loadFromImage(big, crop, 1, true);
  const QImage src = flat.getImage().convertToFormat(QImage::Format_RGBA8888);
  QImage want(src.size(), QImage::Format_RGBA8888);
  stencil::core::turnImageRGBA(src.constBits(), src.width(), src.height(), c.getImageTurn(), want.bits());
  check(c.getImage() == want.convertToFormat(QImage::Format_ARGB32), "every pixel matches the one-pass reference");

  std::printf("the wire form:\n");
  const Turn t{12.5, 3, -4};
  const QJsonObject withTurn = fileStore::buildLayoutJson(400, 300, {}, "none", "#7c3aed", {}, 0, {}, false, t);
  const QJsonObject turnJson = withTurn.value("imageTurn").toObject();
  check(turnJson.size() == 3 && turnJson.value("degrees").toDouble() == 12.5 && turnJson.value("dy").toDouble() == -4,
        "a tilted layout carries {degrees, dx, dy}");
  check(!fileStore::buildLayoutJson(400, 300, {}).contains("imageTurn"), "an untilted one carries no key");
  int w = 0, h = 0;
  Turn back;
  fileStore::parseLayoutJson(withTurn, w, h, nullptr, nullptr, nullptr, &back);
  check(same(back, t), "a layout round trip keeps the turn");
  QJsonObject odd = withTurn;
  odd["imageTurn"] = QJsonObject{{"degrees", 270}, {"dx", 0}, {"dy", 0}};
  fileStore::parseLayoutJson(odd, w, h, nullptr, nullptr, nullptr, &back);
  check(same(back, Turn{-90, 0, 0}), "the degrees are read normalized");
  odd["imageTurn"] = QJsonObject{{"degrees", "7"}, {"dx", 0}, {"dy", 0}};
  back = t;
  fileStore::parseLayoutJson(odd, w, h, nullptr, nullptr, nullptr, &back);
  check(same(back, Turn{}), "anything but three numbers is no turn");
  Project pr;
  pr.imageTurn = t;
  check(same(fileStore::projectFromJson(fileStore::projectToJson(pr)).imageTurn, t), "a saved project keeps it");
  check(!fileStore::projectToJson(Project{}).contains("imageTurn"), "…and an untilted one writes none");

  std::printf(failures ? "\nFAILED (%d)\n" : "\nOK\n", failures);
  return failures ? 1 : 0;
}
