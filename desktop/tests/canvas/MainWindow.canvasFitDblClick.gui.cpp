// MainWindow GUI e2e — A plain double-click on the canvas, or the margin round it, fits the picture as the fit button
// does; never while drawing, where the second press breaks the chain (browser ui/bindings/viewport/fitOnDoubleClick.js).
// Shared ground (helpers, the loaded window, the motion pins) is in MainWindow.gui.hpp.
#include "../MainWindow.gui.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void doubleClickFitsThePicture() {
    const auto still = withoutMotion();
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1200, 900);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QImage picture(1600, 1200, QImage::Format_ARGB32);
    picture.fill(Qt::darkCyan);
    win.canvas->loadFromImage(picture);
    QTRY_VERIFY(win.canvas->hasImage());
    win.canvas->setLines({});
    win.fitToWindow();
    settleLayout(&win, 40);
    const double fit = win.canvas->getScale();
    const auto zoomIn = [&win, fit] {
      win.setZoomAnchored(fit * 2, win.scroll->viewport()->rect().center());
      settleLayout(&win, 20);
      QVERIFY(std::abs(win.canvas->getScale() - fit) > 0.01);
    };

    zoomIn();
    QTest::mouseDClick(win.canvas, Qt::LeftButton, Qt::NoModifier, QPoint(win.canvas->width() / 2, win.canvas->height() / 2));
    QTRY_VERIFY2(std::abs(win.canvas->getScale() - fit) < 0.01, "a double-click on the picture fits it");

    win.setZoomAnchored(fit * 0.5, win.scroll->viewport()->rect().center());
    settleLayout(&win, 20);
    QVERIFY(std::abs(win.canvas->getScale() - fit) > 0.01);
    QTest::mouseDClick(win.scroll->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(3, 3));
    QTRY_VERIFY2(std::abs(win.canvas->getScale() - fit) < 0.01, "…and one on the margin round it");

    zoomIn();
    const double zoomed = win.canvas->getScale();
    win.canvas->startDrawingMode();
    QTest::mouseDClick(win.canvas, Qt::LeftButton, Qt::NoModifier, QPoint(win.canvas->width() / 2, win.canvas->height() / 2));
    QTest::qWait(100);
    QCOMPARE(win.canvas->getScale(), zoomed);   // drawing: the second press is the chain's, not a fit
    win.canvas->stopDrawingMode();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.canvasFitDblClick.gui.moc"
