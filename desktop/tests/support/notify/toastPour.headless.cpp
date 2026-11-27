// Headless check for a toast dismissed while Sliding pours it in (support/notify/ToastStack): the
// entrance's picture goes at once and never lands, the toast stays out under its exit's pour, and both
// it and every picture are gone after. On the minimal platform, where Sliding plays (offscreen declines it).
#include "Notifications.hpp"
#include "ToastStack.hpp"
#include "notificationsParts.hpp"

#include <QApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QPointer>
#include <QWidget>
#include <cstdio>
#include <functional>

#include "../../support/check.hpp"

namespace {
  bool pumpUntil(const std::function<bool()>& ready, int ms) {
    QElapsedTimer t;
    t.start();
    while (!ready() && t.elapsed() < ms) QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    return ready();
  }
}  // namespace

int main(int argc, char** argv) {
  qputenv("QT_QPA_PLATFORM", "minimal");
  qunsetenv("STENCIL_NO_ANIM");
  QApplication app(argc, argv);
  stencil::support::setMotionMode(stencil::support::MotionMode::SLIDE);
  QWidget host;
  host.resize(600, 400);
  host.show();
  stencil::gui::Notifications notify(&host);
  check(stencil::gui::slidesToEdge(), "Sliding plays on this platform");
  const auto ghosts = [&host] {
    int n = 0;
    for (QWidget* g : host.findChildren<QWidget*>(QStringLiteral("stencilModalGenie"))) n += g->isVisible();
    return n;
  };

  // Its life ends a third of the way into the pour (POPUP_GENIE_MS).
  notify.toasts()->show(QStringLiteral("pouring in"), stencil::gui::NotifyLevel::INFO, 140);
  QPointer<QLabel> toast = notify.toasts()->lastToast();
  auto* fx = toast ? qobject_cast<QGraphicsOpacityEffect*>(toast->graphicsEffect()) : nullptr;
  check(toast && fx && ghosts() == 1 && fx->opacity() == 0.0, "its picture pours in, the toast veiled under it");
  check(pumpUntil([&toast] { return !toast || toast->property(stencil::gui::LEAVING_PROPERTY).toBool(); }, 1000)
            && toast, "dismissed before the pour lands");
  check(pumpUntil([&ghosts] { return ghosts() == 1; }, 50), "the entrance's picture is gone, the exit's pours");
  check(toast && fx->opacity() == 0.0, "the toast stays out: the pour that was cut short never lands");
  check(pumpUntil([&toast] { return !toast; }, 2000), "the toast goes");
  check(pumpUntil([&ghosts] { return ghosts() == 0; }, 2000), "and its exit's picture lands and goes");
  check(notify.toasts()->lastToast() == nullptr, "nothing is left standing");
  std::printf("%s\n", failures ? "FAILED" : "OK");
  return failures ? 1 : 0;
}
