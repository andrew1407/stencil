// MainWindow GUI e2e — Escape cancels the nearest thing first: a Shift+drag zoom band with Shift still
// held, and in fullscreen the selection before the mode (browser ui/bindings/keys/escapeFirst.js).
// Shared ground (helpers, the loaded window, the motion pins) is in MainWindow.gui.hpp.
#include "../MainWindow.gui.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void shiftEscapeDropsTheZoomBandUnframed() {
    MainWindow win(nullptr, false);
    CanvasWidget* canvas = openLoaded(win);
    QTRY_VERIFY_WITH_TIMEOUT(canvas->hasImage(), 5000);
    const double before = canvas->getScale();
    const QPoint a(canvas->width() / 4, canvas->height() / 4);
    const QPoint b(canvas->width() / 2, canvas->height() / 2);
    QTest::mousePress(canvas, Qt::LeftButton, Qt::ShiftModifier, a);
    QTest::mouseMove(canvas, b);
    QVERIFY(canvas->isZoomBandActive());
    QTest::keyClick(canvas, Qt::Key_Escape, Qt::ShiftModifier);
    QVERIFY2(!canvas->isZoomBandActive(), "Shift+Escape must drop the band");
    QTest::mouseRelease(canvas, Qt::LeftButton, Qt::ShiftModifier, b);
    beat();
    QCOMPARE(canvas->getScale(), before);
  }

  void fullscreenEscapeDropsTheSelectionThenLeaves() {
    MainWindow win(nullptr, false);
    CanvasWidget* canvas = openLoaded(win);
    QTRY_VERIFY_WITH_TIMEOUT(canvas->hasImage(), 5000);
    QAction* start = actionByText(&win, "Start Drawing");
    QAction* newLine = actionByText(&win, "New Line");
    QVERIFY(start && newLine);
    const int W = canvas->width(), H = canvas->height();
    start->trigger();
    for (const QPoint& p : {QPoint(W / 4, H / 4), QPoint(W / 2, H / 2)}) {
      QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, p);
      beat();
    }
    newLine->trigger();
    QCOMPARE(static_cast<int>(canvas->getLines().size()), 1);
    canvas->selectLineAt(canvas->getLines()[0].points[0].x, canvas->getLines()[0].points[0].y);
    QCOMPARE(canvas->selectionCount(), 1);

    win.parts.fullscreen.toggleFullscreen();
    QVERIFY(win.parts.fullscreen.state.active);
    QTest::keyClick(canvas, Qt::Key_Escape);
    QCOMPARE(canvas->selectionCount(), 0);
    QVERIFY2(win.parts.fullscreen.state.active, "the first Escape only drops the selection");
    QTest::keyClick(canvas, Qt::Key_Escape);
    QVERIFY2(!win.parts.fullscreen.state.active, "the next one leaves");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.escapeCancels.gui.moc"
