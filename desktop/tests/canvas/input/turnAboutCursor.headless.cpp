// Ctrl+Alt+wheel turns the selection about the cursor, 3° a tick, and stops where a point meets the
// image edge, driven through real wheel events on an offscreen CanvasWidget.
// Browser twin: browser/tests/core/line/rotationClamp.test.js.
#include "CanvasWidget.hpp"
#include <QApplication>
#include <QImage>
#include <QWheelEvent>
#include <cmath>
#include <cstdio>

using namespace stencil::gui;
using stencil::core::Point;

#include "../../support/check.hpp"

namespace {
  void wheel(CanvasWidget& c, QPoint at, int ticks) {
    for (int i = 0; i < ticks; ++i) {
      QWheelEvent e(QPointF(at), QPointF(c.mapToGlobal(at)), QPoint(), QPoint(0, -120), Qt::NoButton,
                    Qt::ControlModifier | Qt::AltModifier, Qt::NoScrollPhase, false);
      QCoreApplication::sendEvent(&c, &e);
    }
  }

  void place(CanvasWidget& c, std::vector<Point> pts) {
    stencil::core::Line line;
    line.points = std::move(pts);
    c.setLines({line});
    c.selectLineByIndex(0);
  }

  bool near(double a, double b) { return std::fabs(a - b) < 1e-6; }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  CanvasWidget c;
  QImage img(400, 300, QImage::Format_RGB32);
  img.fill(Qt::gray);
  c.loadFromImage(img);
  c.resize(c.imageWidth(), c.imageHeight());

  std::printf("a tick about the cursor:\n");
  place(c, {{200, 150}, {240, 150}});
  wheel(c, QPoint(200, 150), 1);
  const auto& one = c.getLines()[0].points;
  const double step = M_PI / 60.0;
  check(near(one[0].x, 200) && near(one[0].y, 150), "the point under the cursor stays put");
  check(near(one[1].x, 200 + 40 * std::cos(step)) && near(one[1].y, 150 + 40 * std::sin(step)),
        "the other turns 3° about it");

  std::printf("the image edge:\n");
  // The load crops to the page's aspect, so the bottom edge is the image's height, not 300.
  const int h = c.imageHeight();
  place(c, {{200, double(h - 20)}, {240, double(h - 20)}});
  wheel(c, QPoint(200, h - 20), 15);
  const auto& edge = c.getLines()[0].points;
  check(near(edge[1].y, h) && near(edge[1].x, 200 + 40 * std::cos(M_PI / 6)),
        "15 ticks stop at 30°, where the point meets the bottom edge");

  std::printf(failures ? "\nFAILED (%d)\n" : "\nOK\n", failures);
  return failures ? 1 : 0;
}
