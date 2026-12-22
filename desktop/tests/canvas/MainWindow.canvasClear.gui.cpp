// MainWindow GUI e2e — a Clear under the selected-line bar: the project goes at once and the picture once the
// bar's space has shut, a selection back before then still lands it, and closing the window meanwhile
// lands the clear. Shared ground (helpers, the loaded window, the motion pins) is in MainWindow.gui.hpp.
#include "../MainWindow.gui.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static stencil::core::Line aLine() {
    stencil::core::Line line;
    line.points = {{20, 20}, {80, 80}};
    return line;
  }

  // The bar up over `canvas`'s one line, at its own height.
  static bool barUp(MainWindow& win, CanvasWidget* canvas) {
    canvas->setLines({aLine()});
    canvas->selectLineByIndex(0);
    return QTest::qWaitFor([&win] { return win.selectedLineDock->maximumHeight() == win.selectedLineBar->height(); }, 2000);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // With the selected-line bar up, clearing lets the project go at once, but the live picture stays while the bar
  // leaves and the view grows, then clears (user report: the dust played a stale, cut frame); one loaded meanwhile stays.
  void clearingUnderTheBarClearsThePictureOnceItsSpaceShuts() {
    const auto motion = withMotion();
    MainWindow win(nullptr, false);
    CanvasWidget* canvas = openLoaded(win);
    for (const bool reload : {false, true}) {
      QVERIFY(barUp(win, canvas));
      win.projectHost.flows.leaveToBlankEditor();   // the user's own Clear
      QVERIFY2(win.projectHost.activeProjectId.isEmpty() && canvas->hasImage(), "the project goes, the picture waits");
      QVERIFY(win.selectedLineDock->isVisible());
      QImage other(64, 64, QImage::Format_RGB32);
      other.fill(Qt::white);
      if (reload) canvas->loadFromImage(other);
      QTRY_VERIFY_WITH_TIMEOUT(!win.selectedLineDock->isVisible(), 2000);
      QTest::qWait(200);
      QTRY_COMPARE(canvas->hasImage(), reload);
      if (reload) continue;
      win.openPathFromOS(guiTestImage());
      QTRY_VERIFY_WITH_TIMEOUT(canvas->hasImage(), 5000);
    }
  }

  // A line selected while the bar is still leaving cannot keep a picture whose project is gone: the clear lands,
  // undusted, and the bar leaves with the selection (browser takeCanvasLeave's cancelled run clears too).
  void aSelectionBackBeforeTheBarHasGoneStillClears() {
    const auto motion = withMotion();
    MainWindow win(nullptr, false);
    CanvasWidget* canvas = openLoaded(win);
    QVERIFY(barUp(win, canvas));
    win.projectHost.flows.leaveToBlankEditor();
    QVERIFY(win.parts.dockChrome.selectedLineClosing());
    canvas->setLines({aLine()});
    canvas->selectLineByIndex(0);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->hasImage(), 2000);
    QVERIFY2(win.projectHost.activeProjectId.isEmpty() && canvas->allLines().empty(), "no picture or line outlives its project");
    QTRY_VERIFY_WITH_TIMEOUT(!win.selectedLineDock->isVisible(), 2000);
  }

  // Closing the window while a Clear waits on the bar's leave lands it now, the state the close keeps.
  void closingDuringAPendingClearLandsIt() {
    const auto motion = withMotion();
    MainWindow win(nullptr, false);
    CanvasWidget* canvas = openLoaded(win);
    QVERIFY(barUp(win, canvas));
    win.projectHost.flows.leaveToBlankEditor();
    QVERIFY(canvas->hasImage());
    win.close();
    QVERIFY2(!canvas->hasImage(), "the close lands the clear that was waiting");
    QTest::qWait(500);
    QVERIFY2(!canvas->hasImage(), "and nothing brings the picture back after");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.canvasClear.gui.moc"
