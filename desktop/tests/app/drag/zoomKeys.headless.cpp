// The zoom keys (app/drag/zoomKeys) on a plain window over a stand-in view and a stepped clock: a tap is
// one ×1.2 step (×2 with Shift), a hold zooms on from the keydown at ×2/s (×4/s) with no jump until the
// key, a modifier or the window's focus goes, auto-repeat adds nothing, and a menu tap is one step
// (user report). Browser twin: browser/tests/ui/bindings/keys/zoomKeys.test.js.
#include "zoomKeys.hpp"
#include "zoomCore.hpp"

#include <QAction>
#include <QApplication>
#include <QKeyEvent>
#include <QLineEdit>
#include <QTest>
#include <QWidget>
#include <algorithm>
#include <cmath>

#include "../../support/check.hpp"

using namespace stencil::gui;
namespace core = stencil::core;

namespace {
  bool near(double a, double b) { return std::abs(a - b) <= 1e-9 * std::max(1.0, std::abs(b)); }
  // An OS auto-repeat: the override and the press, both flagged.
  void repeat(QWidget* w, Qt::Key key, Qt::KeyboardModifiers mods) {
    QKeyEvent so(QEvent::ShortcutOverride, key, mods, QString(), true);
    QApplication::sendEvent(w, &so);
    QKeyEvent press(QEvent::KeyPress, key, mods, QString(), true);
    QApplication::sendEvent(w, &press);
  }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  QWidget window;
  window.resize(200, 100);
  auto* field = new QLineEdit(&window);
  field->setGeometry(0, 60, 100, 24);
  window.show();
  window.activateWindow();
  static_cast<void>(QTest::qWaitForWindowActive(&window));
  window.setFocus();

  double z = 1.0;
  qint64 t = 0;
  bool selection = false;
  ZoomView view;
  view.zoom = [&z] { return z; };
  view.hold = [&z] {
    ZoomHold held;
    held.at = [&z](double v) { z = core::clampScale(v); };
    held.restore = [&z, was = z] { z = was; };
    return held;
  };
  ZoomKeys::Hooks hooks;
  hooks.window = [&window]() -> QWidget* { return &window; };
  hooks.enabled = [] { return true; };
  hooks.bigYields = [&selection] { return selection; };
  hooks.bound = [](const QString& id) {
    if (id == "zoomIn") return QKeySequence("Alt+Up");
    if (id == "zoomOut") return QKeySequence("Alt+Down");
    if (id == "zoomInBig") return QKeySequence("Alt+Shift+Up");
    if (id == "zoomOutBig") return QKeySequence("Alt+Shift+Down");
    return QKeySequence();
  };
  auto* keys = new ZoomKeys(&window, view, hooks, [&t] { return t; });
  // The action a key used to fire on its own, every auto-repeat a step; the press now owns the key.
  int fired = 0;
  auto* act = new QAction(&window);
  act->setShortcut(QKeySequence("Alt+Up"));
  window.addAction(act);
  QObject::connect(act, &QAction::triggered, &window, [&fired] { ++fired; });
  const auto at = [&t](qint64 ms) {
    t = ms;
    QTest::qWait(40);
  };
  const auto tap = [&](Qt::Key key, Qt::KeyboardModifiers mods, qint64 from, Qt::Key up = Qt::Key(0)) {
    t = from;
    QTest::keyPress(&window, key, mods);
    at(from + 60);
    QTest::keyRelease(&window, up ? up : key, mods);
    at(from + 60 + 150 + 20);
  };

  tap(Qt::Key_Up, Qt::AltModifier, 0);
  check(near(z, core::ZOOM_CLICK_FACTOR), "a tap of Alt+↑ is one ×1.2 step");
  check(fired == 0, "the action's shortcut does not step again");
  tap(Qt::Key_Down, Qt::AltModifier, 1000);
  check(near(z, 1.0), "a tap of Alt+↓ is one step back");
  tap(Qt::Key_Equal, Qt::AltModifier, 2000);
  check(near(z, core::ZOOM_CLICK_FACTOR), "a tap of Alt+= is one ×1.2 step");
  tap(Qt::Key_Minus, Qt::AltModifier | Qt::KeypadModifier, 3000);
  check(near(z, 1.0), "and of the numpad's Alt+− one back");
  tap(Qt::Key_Up, Qt::AltModifier | Qt::ShiftModifier, 4000);
  check(near(z, core::ZOOM_CLICK_FACTOR_BIG), "a tap of Alt+Shift+↑ is one ×2 step");
  tap(Qt::Key_Underscore, Qt::AltModifier | Qt::ShiftModifier, 5000);
  check(near(z, 1.0), "a tap of Alt+Shift+− one ×2 step back");

  z = 0.43;
  t = 10000;
  QTest::keyPress(&window, Qt::Key_Up, Qt::AltModifier);
  at(10030);
  check(near(z, heldZoom(0.43, +1, 30)) && z < 0.43 * 1.03, "30 ms into a hold the zoom moved 30 ms' worth, no jump");
  for (qint64 ms = 10100; ms <= 11500; ms += 100) {
    repeat(&window, Qt::Key_Up, Qt::AltModifier);
    at(ms);
    check(near(z, 0.43 * std::pow(core::ZOOM_HOLD_RATE, (ms - 10000) / 1000.0)), "the hold goes on at ×2/s through auto-repeat");
  }
  check(fired == 0, "no auto-repeat reaches the action");
  QTest::keyRelease(&window, Qt::Key_Up, Qt::AltModifier);
  const double stopped = z;
  at(12000);
  check(z == stopped, "the keyup stops the hold where it stands");

  z = 1.0;
  t = 20000;
  QTest::keyPress(&window, Qt::Key_Down, Qt::AltModifier | Qt::ShiftModifier);
  at(20800);
  check(near(z, std::pow(core::ZOOM_HOLD_RATE_BIG, -0.8)), "a big hold zooms out at ×4/s");
  QTest::keyRelease(&window, Qt::Key_Shift, Qt::AltModifier);
  at(21200);
  check(near(z, std::pow(core::ZOOM_HOLD_RATE_BIG, -0.8)), "releasing a modifier ends the hold");

  z = 1.0;
  t = 30000;
  QTest::keyPress(&window, Qt::Key_Equal, Qt::AltModifier);
  at(30500);
  QEvent deactivate(QEvent::WindowDeactivate);
  QApplication::sendEvent(&window, &deactivate);
  at(31000);
  check(near(z, std::pow(core::ZOOM_HOLD_RATE, 0.5)), "the window losing focus ends the hold");

  z = 1.0;
  t = 40000;
  for (int i = 0; i < 3; ++i) tap(Qt::Key_Up, Qt::AltModifier, 40000 + i * 80);
  at(41000);
  check(near(z, std::pow(core::ZOOM_CLICK_FACTOR, 3)), "quick repeated taps add up exactly");

  z = 1.0;
  selection = true;
  tap(Qt::Key_Up, Qt::AltModifier | Qt::ShiftModifier, 50000);
  check(z == 1.0, "with a selection Alt+Shift+↑ is the flip's, not the zoom's");
  selection = false;

  field->setFocus();
  tap(Qt::Key_Equal, Qt::AltModifier, 60000);
  check(z == 1.0, "a text box keeps Alt+=");
  window.setFocus();

  z = 2.0;
  t = 70000;
  keys->tap(-1);
  at(70300);
  check(near(z, 2.0 / core::ZOOM_CLICK_FACTOR), "a menu tap is one step");

  delete keys;
  return failures ? 1 : 0;
}
