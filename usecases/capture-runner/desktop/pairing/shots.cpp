// The pairing shots under usecases/docs/desktop/img: a second window joins this one over a loopback
// link, as tests/app/pair/MainWindow.pairSync.gui.cpp pairs two, for the host's Pairing window with
// its guest and the two editing one picture side by side; the guest's own shots are guest.cpp. Each
// window gives the name set here, never the machine's.
#include "../captureStrip.hpp"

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
  constexpr int GAP = 8;            // px between the two, as the browser's pair clips leave

  // Numbered frames of two windows side by side, a drawn pointer on the one being worked.
  class PairStrip {
   public:
    PairStrip(QWidget* left, QWidget* right, const QString& name) : sides{left, right}, dir(framesDir() + "/" + name) {
      QDir(dir).removeRecursively();
      QDir().mkpath(dir);
    }
    void point(int side, const QPoint& global) { on = side; at = global; shown = true; }
    void press(int side, const QPoint& global) { point(side, global); ring = RING_FRAMES; }
    void frame(int times = 1) {
      for (int i = 0; i < times; ++i) {
        if (i > 0 && ring == 0) { QFile::copy(path(count), path(count + 1)); ++count; continue; }
        grabOne();
      }
    }

   private:
    void grabOne() {
      QCoreApplication::processEvents();
      for (QWidget* w : sides) clearToasts(w);
      const QImage l = grabLive(sides[0]).toImage(), r = grabLive(sides[1]).toImage();
      const qreal dpr = l.devicePixelRatio();
      QImage out(QSize(l.width() + r.width() + qRound(GAP * dpr), qMax(l.height(), r.height())),
                 QImage::Format_ARGB32_Premultiplied);
      out.setDevicePixelRatio(dpr);
      out.fill(QColor("#111111"));
      QPainter p(&out);
      const QPoint rightAt(sides[0]->width() + GAP, 0);
      p.drawImage(QPoint(), l);
      p.drawImage(rightAt, r);
      if (shown) {
        const QPointF tip = QPointF(sides[on]->mapFromGlobal(at)) + (on ? QPointF(rightAt) : QPointF());
        if (ring > 0) drawPress(p, tip, 1.0 - double(ring--) / RING_FRAMES);
        drawPointer(p, tip);
      }
      p.end();
      out.save(path(++count), "PNG");
    }
    QString path(int i) const { return QStringLiteral("%1/frame-%2.png").arg(dir).arg(i, 4, 10, QLatin1Char('0')); }
    QWidget* sides[2];
    QString dir;
    int count = 0, on = 0, ring = 0;
    QPoint at;
    bool shown = false;
  };

  QPoint at(QWidget* canvas, const QPointF& f) { return QPoint(int(canvas->width() * f.x()), int(canvas->height() * f.y())); }

  void mouse(QWidget* canvas, QEvent::Type type, const QPoint& local, Qt::MouseButtons held) {
    QMouseEvent ev(type, QPointF(local), QPointF(canvas->mapToGlobal(local)),
                   type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, held, Qt::NoModifier);
    QApplication::sendEvent(canvas, &ev);
  }

  // The Pairing window from its action, with its folded Connected guests opened, photographed in its loop.
  void grabPairDialog(MainWindow& win, QAction* act) {
    bool done = false;
    QTimer::singleShot(0, [&] {
      QWidget* dlg = nullptr;
      waitUntil([&] { dlg = QApplication::activeModalWidget(); return dlg && dlg->isVisible(); }, 4000);
      QWidget* head = dlg ? dlg->findChild<QWidget*>(QStringLiteral("pairGuestHead")) : nullptr;
      if (head && waitUntil([&] { return head->isVisible(); }, 8000)) {
        if (!head->property("expanded").toBool()) QTest::mouseClick(head, Qt::LeftButton);
        pumpFor(800);
        saveOver(QStringLiteral("pair-dialog"), &win, dlg);
      } else {
        std::printf("  pair-dialog SKIPPED (no Connected guests)\n");
      }
      done = true;
      if (auto* d = qobject_cast<QDialog*>(dlg)) d->reject(); else if (dlg) dlg->close();
    });
    QObject safety;
    QTimer::singleShot(12000, &safety, [] { if (QWidget* stuck = QApplication::activeModalWidget()) stuck->close(); });
    act->trigger();
    waitUntil([&] { return done; }, 13000);
    pumpFor(200);
  }
}  // namespace

void MainWindowGuiTest::pairShots(MainWindow& win, const ShotSet& shots) {
  if (!shots.hasAny({"pair-dialog", "pair-coedit", "pair-viewer", "pair-chat"})) return;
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

  if (shots.has("pair-dialog")) grabPairDialog(win, win.acts.pair);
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
    PairStrip strip(&win, &guest, QStringLiteral("pair-coedit"));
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
