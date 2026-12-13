// A picture's Sliding arrival (support/genie/canvasSlide): one pour at a time over a canvas, a newer picture ending
// the one still in flight, and an effect the canvas already wears left on it under a skin.
// Browser twin: browser/js/ui/motion/control/canvasSlide.js.
#include "../../../src/support/genie/canvasSlide.hpp"
#include "../../../src/support/motionPrefs.hpp"
#include "../../../src/support/skinPrefs.hpp"

#include <QApplication>
#include <QElapsedTimer>
#include <QGraphicsOpacityEffect>
#include <QPointer>
#include <QWidget>

#include "../check.hpp"

using namespace stencil::support;

namespace {
  QList<QWidget*> arrivals(QWidget& window) { return window.findChildren<QWidget*>(QStringLiteral("canvasArrival")); }
  // The arrival plays a turn after it is asked for, once the canvas is laid out.
  QList<QWidget*> arrivalsAfterATurn(QWidget& window) {
    QElapsedTimer t;
    t.start();
    while (arrivals(window).isEmpty() && t.elapsed() < 2000) QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    return arrivals(window);
  }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  setMotionMode(MotionMode::SLIDE);
  QWidget window;
  window.resize(480, 360);
  auto* view = new QWidget(&window);
  view->setGeometry(20, 20, 440, 320);
  auto* canvas = new QWidget(view);
  canvas->setGeometry(40, 30, 360, 260);
  window.show();
  check(!motionReduced(), "motion runs");

  playCanvasArrival(canvas);
  const QList<QWidget*> first = arrivalsAfterATurn(window);
  check(first.size() == 2, "a picture pours in: its ghost over the window, a cover under it on the canvas");
  QList<QPointer<QWidget>> overtaken;
  for (QWidget* w : first) overtaken << w;

  playCanvasArrival(canvas);
  QCoreApplication::processEvents();
  bool isGone = !overtaken.isEmpty();
  for (const QPointer<QWidget>& w : overtaken) isGone = isGone && !w;
  check(isGone, "a second picture ends the pour still in flight");
  check(arrivals(window).size() == 2, "…and pours in itself, over a canvas it could measure");
  qDeleteAll(arrivals(window));

  setSkin(Skin::CREED);
  const QPointer<QGraphicsOpacityEffect> worn = new QGraphicsOpacityEffect(canvas);
  canvas->setGraphicsEffect(worn);
  playCanvasArrival(canvas);
  check(arrivalsAfterATurn(window).size() == 2 && worn && canvas->graphicsEffect() == worn,
        "under a skin the arrival leaves the canvas the effect it already wears");
  setSkin(Skin::DEFAULT);

  return failures ? 1 : 0;
}
