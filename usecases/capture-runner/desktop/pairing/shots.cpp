// The pairing shots under usecases/docs/desktop/img: a second window joins this one over a loopback
// link, as tests/app/pair/MainWindow.pairSync.gui.cpp pairs two, for the two editing one picture side
// by side; the guest's own shots are guest.cpp, the pairing by codes connect.cpp. Each window gives
// the name set here, never the machine's.
#include "strip.hpp"

#include "CanvasWidget.hpp"
#include "pair/PairController.hpp"
#include "PairLink.hpp"

#include <QScopeGuard>
#include <QMouseEvent>
#include <QTest>
#include <QToolButton>

using namespace stencil::gui;
namespace pair = stencil::net::pair;

namespace {
  constexpr QSize SIDE(860, 640);   // each window in the clip; the GIF scales the pair to its width

  QPoint at(QWidget* canvas, const QPointF& f) { return QPoint(int(canvas->width() * f.x()), int(canvas->height() * f.y())); }

  void mouse(QWidget* canvas, QEvent::Type type, const QPoint& local, Qt::MouseButtons held) {
    QMouseEvent ev(type, QPointF(local), QPointF(canvas->mapToGlobal(local)),
                   type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, held, Qt::NoModifier);
    QApplication::sendEvent(canvas, &ev);
  }
}  // namespace

void MainWindowGuiTest::pairShots(MainWindow& win, const ShotSet& shots) {
  if (!shots.hasAny({"pair-coedit", "pair-viewer", "pair-chat"})) return;
  const QSize before = win.size();
  MainWindow guest(nullptr, /*restoreLast=*/false);
  win.pairing->h.localName = [] { return QStringLiteral("Studio"); };
  guest.pairing->h.localName = [] { return QStringLiteral("Laptop"); };
  const auto follow = qScopeGuard([was = PairFollow::readOn()] { PairFollow::writeOn(was); });
  PairFollow::writeOn(true);
  useProject(win, "poster", "Shared poster", subject());
  win.canvas->setLines({});
  fit(win);
  guest.resize(SIDE);
  guest.show();
  bool hosted = false, joined = false;
  win.pairing->host({}, [&hosted](bool ok, QString) { hosted = ok; });
  waitUntil([&] { return hosted; }, 5000);
  const auto [hostEnd, guestEnd] = pair::loopbackPair(win.pairing.get());
  pair::PairHost::LinkOptions opts;
  opts.access = [] { return QStringLiteral("edit"); };
  opts.secret = QStringLiteral("capture");
  opts.verification = QStringLiteral("482913");
  win.pairing->addGuestLink(hostEnd, opts);
  guest.pairing->join(guestEnd, opts.secret, [&joined](bool ok, QString) { joined = ok; });
  if (!hosted || !waitUntil([&] { return joined && guest.canvas->hasImage(); }, 10000)) {
    std::printf("  pair shots SKIPPED (the windows did not pair)\n");
    win.pairing->leave();
    return;
  }
  pumpFor(400);

  pairGuestShots(win, guest, shots);

  // The host clicks a line in, the guest drags a rectangle; each lands on the other window.
  if (shots.has("pair-coedit")) {
    // Toolbars and the points panel folded away on both: the pictures are what this clip is about.
    for (MainWindow* w : {&win, &guest}) {
      w->resize(SIDE);
      w->acts.toolbars->setChecked(false);
      w->acts.panel->setChecked(false);
      w->acts.showPoints->setChecked(true);
      pumpFor(300);
      fit(*w);
    }
    pairStrip::Film strip(&win, &guest, QStringLiteral("pair-coedit"));
    const auto settle = [&](int frames) { pumpFor(150); strip.frame(frames); };
    settle(DWELL);
    win.acts.startDraw->trigger();
    for (const QPointF& f : {QPointF(0.25, 0.3), QPointF(0.5, 0.18), QPointF(0.75, 0.32)}) {
      strip.press(0, win.canvas->mapToGlobal(at(win.canvas, f)));
      QTest::mouseClick(win.canvas, Qt::LeftButton, Qt::NoModifier, at(win.canvas, f));
      settle(4);
    }
    win.acts.stopDraw->trigger();
    win.acts.deselect->trigger();
    waitUntil([&] { return guest.canvas->getLines().size() == 1; }, 8000);
    settle(DWELL);
    guest.tools.drawModeBtn->click();   // Rect: a press, a drag, a release is one rectangle
    const QPoint a = at(guest.canvas, {0.3, 0.55}), b = at(guest.canvas, {0.7, 0.85});
    strip.press(1, guest.canvas->mapToGlobal(a));
    mouse(guest.canvas, QEvent::MouseButtonPress, a, Qt::LeftButton);
    for (int i = 1; i <= 8; ++i) {
      const QPoint p = a + (b - a) * (i / 8.0);
      strip.point(1, guest.canvas->mapToGlobal(p));
      mouse(guest.canvas, QEvent::MouseMove, p, Qt::LeftButton);
      strip.frame();
    }
    mouse(guest.canvas, QEvent::MouseButtonRelease, b, Qt::NoButton);
    guest.acts.deselect->trigger();
    waitUntil([&] { return win.canvas->getLines().size() == 2; }, 8000);
    settle(DWELL * 2);
  }
  win.pairing->leave();
  win.acts.toolbars->setChecked(true);
  win.acts.panel->setChecked(true);
  pumpFor(300);
  win.resize(before);
  pumpFor(150);
}
