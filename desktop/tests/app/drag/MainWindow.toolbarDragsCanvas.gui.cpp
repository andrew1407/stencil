// MainWindow GUI e2e — Dragging the canvas and zoom icons (app/drag): clear-all dropped on the
// canvas asks as its click does, a yes clearing as one undo step, rotate and flip apply there as their click does, and
// nothing happens elsewhere; zoom −/+ follow the pointer's distance and fit steps over them, each
// restoring the starting zoom when released back on itself. Shared ground is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "iconDragGui.hpp"
#include "iconDrag.hpp"
#include "zoomFollow.hpp"
#include "../../steppedFrames.gui.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  static QPoint canvasMid(const MainWindow& win) { return win.scroll->mapToGlobal(win.scroll->rect().center()); }
  // On the header row's empty end: off the canvas and off every icon.
  static QPoint offCanvas(const MainWindow& win) {
    return win.tools.headerToolbar->mapToGlobal(QPoint(win.tools.headerToolbar->width() - 30, 12));
  }
  static int glows(const MainWindow& win) { return dropGlows(win, stencil::support::DROP_GLOW_NAME); }
  static bool near(double a, double b) { return std::abs(a - b) <= 0.01 * b; }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void clearAllDroppedOnTheCanvasAsksAsItsClickDoes() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    stencil::core::Line a, b;
    a.points = {{20, 20}, {80, 60}};
    b.points = {{40, 90}, {120, 30}};
    win.canvas->commitLines({a, b});
    settleLayout(&win, 150);
    QWidget* icon = win.buttonForAction(win.acts.clearAll);
    QVERIFY(icon && icon->isEnabled());
    const int steps = win.canvas->historySize();
    ModalSeen elsewhere;
    catchModal(elsewhere, 600);
    dragIcon(icon, offCanvas(win), offCanvas(win));
    QTest::qWait(700);
    QVERIFY2(!elsewhere.seen, "dropped off the canvas, nothing asks");
    QCOMPARE(int(win.canvas->getLines().size()), 2);
    ModalSeen declined;
    const QString dir = qEnvironmentVariable("STENCIL_DRAG_SHOTS");
    if (!dir.isEmpty()) declined.shot = dir + QStringLiteral("/clear-drop-confirm.png");
    catchModal(declined, 3000);
    liftIcon(icon);
    QCOMPARE(glows(win), 1);
    dropIcon(icon, canvasMid(win));
    QTRY_VERIFY2(declined.seen, "the drop opens the click's confirm");
    QCOMPARE(int(win.canvas->getLines().size()), 2);   // declined: every line stays
    QCOMPARE(win.canvas->historySize(), steps);
    QVERIFY(!win.canvas->previewingEdit());
    QCOMPARE(glows(win), 0);
    QLabel* toast = win.notify->toasts()->lastToast();
    QVERIFY2(toast && toast->text().contains(QStringLiteral("Clear canceled")), "…and says so, as the click does");
    ModalSeen yes;
    yes.accept = true;
    catchModal(yes, 3000);
    dragIcon(icon, canvasMid(win), canvasMid(win));
    QTRY_VERIFY(win.canvas->getLines().empty());
    QVERIFY(yes.seen);
    toast = win.notify->toasts()->lastToast();
    QVERIFY(toast && toast->text().contains(QStringLiteral("All lines cleared")));
    win.acts.undo->trigger();
    QCOMPARE(int(win.canvas->getLines().size()), 2);   // one undo step brings both back
  }

  void rotateAndFlipApplyOnlyOnTheCanvas() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    settleLayout(&win, 150);
    const int q0 = win.canvas->getRotationQuarters();
    dragIcon(win.buttonForAction(win.acts.rotateRight), offCanvas(win), offCanvas(win));
    QCOMPARE(win.canvas->getRotationQuarters(), q0);
    dragIcon(win.buttonForAction(win.acts.rotateRight), canvasMid(win), canvasMid(win));
    QTRY_COMPARE(win.canvas->getRotationQuarters(), (q0 + 1) % 4);
    dragIcon(win.buttonForAction(win.acts.rotateLeft), canvasMid(win), canvasMid(win));
    QTRY_COMPARE(win.canvas->getRotationQuarters(), q0);
    const bool mirrored = win.canvas->getMirrored();
    QWidget* flip = win.buttonForAction(win.acts.flipImage);
    dragIcon(flip, canvasMid(win), iconCentre(flip));
    QCOMPARE(win.canvas->getMirrored(), mirrored);   // released back on its icon
    dragIcon(flip, canvasMid(win), canvasMid(win));
    QTRY_COMPARE(win.canvas->getMirrored(), !mirrored);
    QVERIFY(win.canvas->canUndo());
  }

  void zoomIconsFollowThePointerAndComeBackOnTheIcon() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    settleLayout(&win, 150);
    win.setZoom(1.0);
    QWidget* in = win.buttonForAction(win.acts.zoomIn);
    QWidget* out = win.buttonForAction(win.acts.zoomOut);
    const QPoint from = in->mapToGlobal(QRectF(in->rect()).center().toPoint());
    liftIcon(in);
    iconMouse(in, QEvent::MouseMove, from + QPoint(0, 150));
    const double far = win.canvas->getScale();
    QVERIFY2(near(far, std::exp(stencil::gui::ZOOM_DRAG_K * 150)), "150 px out, + zooms by e^(k·150)");
    QCOMPARE(win.zoom->currentText(), QString::number(qRound(far * 100)));
    iconMouse(in, QEvent::MouseMove, from + QPoint(0, 60));
    QVERIFY2(win.canvas->getScale() < far, "moving back toward + brings the zoom back down");
    dropIcon(in, from + QPoint(0, 60));
    const double kept = win.canvas->getScale();
    QVERIFY(near(kept, std::exp(stencil::gui::ZOOM_DRAG_K * 60)));
    dragIcon(out, iconCentre(out) + QPoint(260, 120), iconCentre(out));
    QCOMPARE(win.canvas->getScale(), kept);   // released on −: the zoom from before the press
    dragIcon(out, iconCentre(out) + QPoint(0, 300), iconCentre(out) + QPoint(0, 300));
    QVERIFY2(near(win.canvas->getScale(), kept / 8), "300 px out, − zooms ÷8");
    const double before = win.canvas->getScale();
    QTest::mouseClick(in, Qt::LeftButton);
    // One click factor, and no second step from the button's action (user report).
    QTRY_VERIFY2(std::abs(win.canvas->getScale() - before * stencil::core::ZOOM_CLICK_FACTOR) < 1e-6,
                 "a plain click on + steps the zoom one click factor");
    QTest::qWait(250);
    QVERIFY2(std::abs(win.canvas->getScale() - before * stencil::core::ZOOM_CLICK_FACTOR) < 1e-6, "…and only that");
  }

  // Held, + zooms on from the press with no hop and stops on the release (user report). On stepped frames the
  // zoom is the held rate at the frame clock's time on every frame.
  void holdingPlusZoomsOnUntilTheRelease() {
    using stencil::support::FramePulse;
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    settleLayout(&win, 150);
    win.setZoom(0.5);
    QWidget* in = win.buttonForAction(win.acts.zoomIn);
    const SteppedFrames frames;
    const qint64 t0 = FramePulse::now();
    const auto onRate = [t0] { return 0.5 * std::pow(stencil::core::ZOOM_HOLD_RATE, (FramePulse::now() - t0) / 1000.0); };
    QTest::mousePress(in, Qt::LeftButton);
    QCOMPARE(win.canvas->getScale(), 0.5);
    int beats = 0;
    QStringList off;
    double first = 0;
    const auto sampler = SteppedFrames::eachFrame([&] {
      const double z = win.canvas->getScale();
      if (++beats == 1) first = z;
      if (std::abs(z - onRate()) > 1e-9 * z && off.size() < 5) off << QStringLiteral("frame %1: %2 for %3").arg(beats).arg(z).arg(onRate());
    });
    QVERIFY(QTest::qWaitFor([&] { return FramePulse::now() - t0 >= 600; }, 30000));
    QVERIFY2(first > 0.5 && first < 0.5 * stencil::core::ZOOM_CLICK_FACTOR, qPrintable(QStringLiteral("a hop at the press: %1").arg(first)));
    QVERIFY2(off.isEmpty(), qPrintable(off.join(QStringLiteral("; "))));
    QVERIFY2(win.canvas->getScale() > 0.5 * stencil::core::ZOOM_CLICK_FACTOR, "the hold zooms on");
    QTest::mouseRelease(in, Qt::LeftButton);
    const double stopped = win.canvas->getScale();
    QVERIFY2(std::abs(stopped - onRate()) <= 1e-9 * stopped, "it stops on the release, at the held rate");
    const int at = beats;
    QVERIFY(QTest::qWaitFor([&] { return beats >= at + 10; }, 10000));
    QCOMPARE(win.canvas->getScale(), stopped);
  }

  void theFitDragStepsOnMinusAndPlusAndRestoresOnItself() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    settleLayout(&win, 150);
    win.setZoom(1.0);
    QWidget* fit = win.tools.zoomFitBtn;
    QWidget* in = win.buttonForAction(win.acts.zoomIn);
    QWidget* out = win.buttonForAction(win.acts.zoomOut);
    liftIcon(fit);
    QCOMPARE(glows(win), 3);   // − and + start shining, and the canvas the fit previews on
    iconMouse(fit, QEvent::MouseMove, iconCentre(in));
    QTRY_VERIFY2(win.canvas->getScale() >= 1.0 + 2 * stencil::core::ZOOM_HOLD_STEP - 1e-9, "resting on + steps the zoom in");
    iconMouse(fit, QEvent::MouseMove, iconCentre(out));
    const double stepped = win.canvas->getScale();
    QTRY_VERIFY2(win.canvas->getScale() < stepped, "resting on − steps it out");
    dropIcon(fit, iconCentre(fit));
    QCOMPARE(win.canvas->getScale(), 1.0);   // released on fit: the zoom from the drag's start
    QCOMPARE(glows(win), 0);
    liftIcon(fit);
    iconMouse(fit, QEvent::MouseMove, iconCentre(in));
    QTRY_VERIFY(win.canvas->getScale() > 1.0);
    dropIcon(fit, offCanvas(win));   // the canvas is where a drop keeps the fit
    const double kept = win.canvas->getScale();
    QTest::qWait(stencil::gui::HOLD_ZOOM_TICK_MS * 2);
    QVERIFY2(kept > 1.0 && win.canvas->getScale() == kept, "released elsewhere, the zoom stays and stops");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.toolbarDragsCanvas.gui.moc"
