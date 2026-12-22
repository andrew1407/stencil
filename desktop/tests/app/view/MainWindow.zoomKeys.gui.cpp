// MainWindow GUI e2e — the zoom keys press as the − / + buttons do (app/drag/zoomKeys): a tap of Alt+↑,
// Alt+= or Alt+Shift+↓ is one click step, a hold zooms on at the held rate through auto-repeat until the
// keyup, and the View menu's Zoom In is one ×1.2 step (user report). Shared ground is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "zoomPan.hpp"
#include "../../steppedFrames.gui.hpp"

#include <QElapsedTimer>
#include <cmath>

class MainWindowGuiTest : public QObject {
  Q_OBJECT
  using FramePulse = stencil::support::FramePulse;

  static bool near(double a, double b) { return std::abs(a - b) <= 1e-9 * std::max(1.0, b); }
  static void autoRepeat(QWidget* w, Qt::Key key, Qt::KeyboardModifiers mods) {
    QKeyEvent so(QEvent::ShortcutOverride, key, mods, QString(), true);
    QApplication::sendEvent(w, &so);
    QKeyEvent press(QEvent::KeyPress, key, mods, QString(), true);
    QApplication::sendEvent(w, &press);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aTapOfAZoomKeyIsOneClickStep() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    settleLayout(&win, 150);
    win.canvas->setFocus();
    win.setZoom(1.0);
    QTest::keyClick(win.canvas, Qt::Key_Up, Qt::AltModifier);
    QTRY_VERIFY2(near(win.canvas->getScale(), stencil::core::ZOOM_CLICK_FACTOR), "Alt+↑ steps ×1.2");
    QTest::qWait(250);
    QVERIFY2(near(win.canvas->getScale(), stencil::core::ZOOM_CLICK_FACTOR), "…and only that");
    QTest::keyClick(win.canvas, Qt::Key_Equal, Qt::AltModifier);
    QTRY_VERIFY2(near(win.canvas->getScale(), std::pow(stencil::core::ZOOM_CLICK_FACTOR, 2)), "Alt+= steps ×1.2");
    win.setZoom(2.0);
    QTest::keyClick(win.canvas, Qt::Key_Down, Qt::AltModifier | Qt::ShiftModifier);
    QTRY_VERIFY2(near(win.canvas->getScale(), 2.0 / stencil::core::ZOOM_CLICK_FACTOR_BIG), "Alt+Shift+↓ steps ÷2");
  }

  // On stepped frames the hold is the held rate at the frame clock's time on every frame: nothing at the keydown
  // itself, no jump on the first frame, and not one step past the keyup.
  void holdingAZoomKeyZoomsOnUntilTheKeyup() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    settleLayout(&win, 150);
    win.canvas->setFocus();
    win.setZoom(0.5);
    const SteppedFrames frames;
    const qint64 t0 = FramePulse::now();
    const auto onRate = [t0] { return 0.5 * std::pow(stencil::core::ZOOM_HOLD_RATE, (FramePulse::now() - t0) / 1000.0); };
    QTest::keyPress(win.canvas, Qt::Key_Up, Qt::AltModifier);
    QCOMPARE(win.canvas->getScale(), 0.5);
    int beats = 0;
    QStringList off;
    double first = 0;
    const auto sampler = SteppedFrames::eachFrame([&] {
      const double z = win.canvas->getScale();
      if (++beats == 1) first = z;
      if (!near(z, onRate()) && off.size() < 5) off << QStringLiteral("frame %1: %2 for %3").arg(beats).arg(z).arg(onRate());
      if (beats % 2 == 0) autoRepeat(win.canvas, Qt::Key_Up, Qt::AltModifier);
    });
    QVERIFY(QTest::qWaitFor([&] { return FramePulse::now() - t0 >= 700; }, 30000));
    QVERIFY2(first > 0.5 && first < 0.5 * stencil::core::ZOOM_CLICK_FACTOR, qPrintable(QStringLiteral("a jump at the keydown: %1").arg(first)));
    QVERIFY2(off.isEmpty(), qPrintable(off.join(QStringLiteral("; "))));
    QTest::keyRelease(win.canvas, Qt::Key_Up, Qt::AltModifier);
    const double stopped = win.canvas->getScale();
    QVERIFY2(near(stopped, onRate()), qPrintable(QStringLiteral("the hold reached %1, not ×2/s (%2)").arg(stopped).arg(onRate())));
    const int at = beats;
    QVERIFY(QTest::qWaitFor([&] { return beats >= at + 10; }, 10000));
    QCOMPARE(win.canvas->getScale(), stopped);
  }

  // Held from near a limit, − or + zooms on monotonically and rests at the limit, the hand's drift into a drag
  // included: no bounce back to where the press began (user report).
  void holdingMinusOrPlusStopsCleanlyAtTheLimit() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    settleLayout(&win, 150);
    for (const int sign : {-1, 1}) {
      QWidget* button = win.buttonForAction(sign < 0 ? win.acts.zoomOut : win.acts.zoomIn);
      QVERIFY(button);
      const double limit = sign < 0 ? stencil::core::ZOOM_MIN : stencil::core::ZOOM_MAX;
      win.setZoom(sign < 0 ? limit * 1.6 : limit / 1.6);
      QTest::mousePress(button, Qt::LeftButton, {}, button->rect().center());
      QStringList seen;
      double last = win.canvas->getScale();
      bool monotone = true;
      QElapsedTimer held;
      held.start();
      while (held.elapsed() < 2500) {
        QTest::qWait(16);
        QMouseEvent jitter(QEvent::MouseMove, QPointF(button->rect().center() + QPoint(held.elapsed() / 16 % 2, 0)),
                           QPointF(button->mapToGlobal(button->rect().center())), Qt::NoButton, Qt::LeftButton, {});
        QApplication::sendEvent(button, &jitter);   // a hand's tremble, inside the drag's slop
        const double z = win.canvas->getScale();
        monotone = monotone && (sign < 0 ? z <= last + 1e-12 : z >= last - 1e-12);
        if (seen.size() < 200) seen << QString::number(z, 'g', 4);
        last = z;
      }
      QPoint off = button->rect().center();
      for (const int dx : {12, 20, 30, 45}) {   // the hand drifts past the slop: a drag takes the long hold over
        off = button->rect().center() + QPoint(0, dx);
        QMouseEvent drift(QEvent::MouseMove, QPointF(off), QPointF(button->mapToGlobal(off)), Qt::NoButton,
                          Qt::LeftButton, {});
        QApplication::sendEvent(button, &drift);
        QTest::qWait(16);
        const double z = win.canvas->getScale();
        monotone = monotone && (sign < 0 ? z <= last + 1e-12 : z >= last - 1e-12);
        seen << QString::number(z, 'g', 4);
        last = z;
      }
      QTest::mouseRelease(button, Qt::LeftButton, {}, off);
      QTest::qWait(250);
      QVERIFY2(monotone, qPrintable(QStringLiteral("held %1, the zoom went back: %2").arg(sign).arg(seen.join(' '))));
      QVERIFY2(near(win.canvas->getScale(), limit), qPrintable(QStringLiteral("ends at %1, not the limit %2")
                                                                  .arg(win.canvas->getScale()).arg(limit)));
    }
  }

  void theViewMenusZoomInIsOneStep() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    settleLayout(&win, 150);
    win.setZoom(1.5);
    QMenu* view = nullptr;
    for (QAction* top : win.menuBar()->actions())
      if (top->menu() && top->menu()->actions().contains(win.acts.zoomIn)) view = top->menu();
    QVERIFY2(view, "Zoom In sits in a menu");
    win.acts.zoomIn->trigger();
    QTRY_VERIFY2(near(win.canvas->getScale(), 1.5 * stencil::core::ZOOM_CLICK_FACTOR), "Zoom In steps ×1.2");
    QTest::qWait(250);
    QVERIFY2(near(win.canvas->getScale(), 1.5 * stencil::core::ZOOM_CLICK_FACTOR), "…and only that");
    win.acts.zoomOut->trigger();
    QTRY_VERIFY2(near(win.canvas->getScale(), 1.5), "Zoom Out steps back");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.zoomKeys.gui.moc"
