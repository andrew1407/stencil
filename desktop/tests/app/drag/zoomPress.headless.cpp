// The − / + press (app/drag/zoomPress) on a plain button over a stand-in view and a stepped clock: a
// click lands one ZOOM_CLICK_FACTOR step at any zoom and clicks nothing else, a hold zooms on from
// the press with no hop and stops on the release (user report). Browser twin:
// browser/tests/ui/bindings/viewport/holdZoom.test.js.
#include "zoomPress.hpp"
#include "zoomCore.hpp"

#include <QApplication>
#include <QMouseEvent>
#include <QPushButton>
#include <QTest>
#include <algorithm>
#include <cmath>

#include "../../support/check.hpp"

using namespace stencil::gui;
namespace core = stencil::core;

namespace {
  void mouse(QWidget* w, QEvent::Type type) {
    const QPointF at = QRectF(w->rect()).center();
    const Qt::MouseButtons held = type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton;
    QMouseEvent e(type, at, w->mapToGlobal(at), Qt::LeftButton, held, Qt::NoModifier);
    QApplication::sendEvent(w, &e);
  }
  bool near(double a, double b) { return std::abs(a - b) <= 1e-9 * std::max(1.0, std::abs(b)); }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  check(near(heldZoom(1.0, +1, zoomClickMs()), core::ZOOM_CLICK_FACTOR), "the click window ends where the hold reaches a click");
  check(near(clickZoom(0.5, -1), 0.5 / core::ZOOM_CLICK_FACTOR), "a click out divides by the factor");

  QWidget window;
  auto* in = new QPushButton("+", &window);
  auto* out = new QPushButton("-", &window);
  out->setGeometry(0, 0, 28, 28);
  in->setGeometry(40, 0, 28, 28);
  window.show();
  int clicks = 0;
  QObject::connect(in, &QPushButton::clicked, &window, [&clicks] { ++clicks; });
  QObject::connect(out, &QPushButton::clicked, &window, [&clicks] { ++clicks; });

  double z = 1.0;
  qint64 t = 0;
  ZoomView view;
  view.zoom = [&z] { return z; };
  view.hold = [&z] {
    ZoomHold held;
    held.at = [&z](double v) { z = core::clampScale(v); };
    held.restore = [&z, was = z] { z = was; };
    return held;
  };
  const auto clock = [&t] { return t; };
  ZoomPress* pin = installZoomPress(in, +1, view, clock);
  ZoomPress* pout = installZoomPress(out, -1, view, clock);
  check(installZoomPress(in, +1, view, clock) == pin, "one press per button");
  // Steps the clock to `ms` and lets a frame run there.
  const auto at = [&t](qint64 ms) {
    t = ms;
    QTest::qWait(40);
  };
  const auto click = [&](QWidget* b, qint64 from) {
    t = from;
    mouse(b, QEvent::MouseButtonPress);
    at(from + 60);
    mouse(b, QEvent::MouseButtonRelease);
    at(from + 60 + 150 + 20);
  };

  for (const double z0 : {0.43, 2.5}) {
    z = z0;
    click(in, 0);
    check(near(z, z0 * core::ZOOM_CLICK_FACTOR), "a click on + lands one click factor in");
    z = z0;
    click(out, 1000);
    check(near(z, z0 / core::ZOOM_CLICK_FACTOR), "a click on − lands one click factor out");
  }
  check(clicks == 0, "the buttons' own click is spent, so their action does not step again");

  z = 0.43;
  t = 5000;
  mouse(in, QEvent::MouseButtonPress);
  at(5030);
  check(near(z, heldZoom(0.43, +1, 30)) && z < 0.43 * 1.03, "30 ms into a hold the zoom moved 30 ms' worth, no hop");
  for (qint64 ms = 5100; ms <= 6000; ms += 300) {
    at(ms);
    check(near(z, heldZoom(0.43, +1, double(ms - 5000))), "the hold goes on at the core's held rate");
  }
  mouse(in, QEvent::MouseButtonRelease);
  const double stopped = z;
  at(6400);
  check(z == stopped && clicks == 0, "released after a hold, the zoom stops where it stands");

  z = 1.0;
  t = 7000;
  mouse(in, QEvent::MouseButtonPress);
  at(7050);
  mouse(in, QEvent::MouseButtonRelease);
  at(7100);
  mouse(in, QEvent::MouseButtonPress);
  at(7150);
  mouse(in, QEvent::MouseButtonRelease);
  at(7400);
  check(near(z, core::ZOOM_CLICK_FACTOR * core::ZOOM_CLICK_FACTOR), "a second click during the first's glide lands two steps");

  z = 1.0;
  t = 8000;
  mouse(out, QEvent::MouseButtonPress);
  at(8100);
  check(pout->pressed() && pout->startZoom() == 1.0, "a held press knows where it began");
  pout->stop();
  const double left = z;
  mouse(out, QEvent::MouseButtonRelease);
  at(8400);
  check(left < 1.0 && z == left, "stop() ends a press where it stands, with no click step after");

  qputenv("STENCIL_NO_ANIM", "1");
  z = 1.0;
  t = 9000;
  mouse(in, QEvent::MouseButtonPress);
  mouse(in, QEvent::MouseButtonRelease);
  check(near(z, core::ZOOM_CLICK_FACTOR), "with motion off a click lands on its release");

  return failures ? 1 : 0;
}
