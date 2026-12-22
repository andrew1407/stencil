// MainWindow GUI e2e — the editor a removed picture leaves is the one a first launch shows (browser body.canvas-empty):
// the skin's own ground across the viewport, no zoom to change, the percent back at 100.
#include "../../MainWindow.gui.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"

#include <QScrollArea>
#include <QSet>
#include <QWheelEvent>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static void dressVice(MainWindow& win) {
    QTest::keyClicks(QApplication::focusWidget() ? QApplication::focusWidget() : &win, QStringLiteral("bewisenovice"));
    QTest::qWait(300);
  }
  static void wheelZoom(MainWindow& win) {
    const QPointF at(win.canvas->width() / 2.0, win.canvas->height() / 2.0);
    QWheelEvent wheel(at, win.canvas->mapToGlobal(at), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::ControlModifier,
                      Qt::NoScrollPhase, false);
    QApplication::sendEvent(win.canvas, &wheel);
    QTest::qWait(30);
  }
  // The colours down a column of the empty canvas, beside its card: one for a flat slab, the camo's spots for more.
  static int coloursBeside(MainWindow& win) {
    const QImage shot = win.grab().toImage();
    if (qEnvironmentVariableIsSet("STENCIL_COMPARE_DIR")) shot.save(qEnvironmentVariable("STENCIL_COMPARE_DIR") + QStringLiteral("/empty-canvas-vice.png"));
    const QPoint top = win.canvas->mapTo(&win, QPoint(6, 0));
    const qreal dpr = shot.devicePixelRatio();
    QSet<QRgb> seen;
    for (int y = 0; y < win.canvas->height(); y += 3) seen.insert(shot.pixel(qRound(top.x() * dpr), qRound((top.y() + y) * dpr)));
    return int(seen.size());
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() {
    if (stencil::support::isVice()) stencil::support::applyViceLook(false);
    stencil::support::setSkin(stencil::support::Skin::DEFAULT);
  }

  // The card's camo runs on behind an empty canvas, on a first launch and after a removed picture alike.
  void underViceTheEmptyCanvasShowsTheCamo() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1200, 860);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dressVice(win);
    if (win.canvas->hasImage()) win.canvas->clearImage();
    QTest::qWait(300);
    QTRY_VERIFY(stencil::support::isVice());
    QVERIFY2(coloursBeside(win) > 1, "a first launch's empty canvas is a flat slab");
    win.openPathFromOS(guiTestImage());
    QTRY_VERIFY(win.canvas->hasImage());
    win.projectHost.flows.resetToBlankEditor();
    QTRY_VERIFY(!win.canvas->hasImage());
    QTest::qWait(300);
    QTRY_VERIFY2(coloursBeside(win) > 1, "a removed picture leaves a flat slab");
  }

  // Nothing to zoom: the controls grey, the percent reads 100, and a wheel over the canvas moves nothing.
  void withNoPictureTheZoomRestsAt100() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1200, 860);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.openPathFromOS(guiTestImage());
    QTRY_VERIFY(win.canvas->hasImage());
    win.setZoom(2.5);
    QCOMPARE(win.zoom->currentText(), QStringLiteral("250"));
    win.projectHost.flows.resetToBlankEditor();
    QTRY_VERIFY(!win.canvas->hasImage());
    QVERIFY(!win.zoom->isEnabled() && !win.acts.zoomIn->isEnabled() && !win.acts.fit->isEnabled());
    QCOMPARE(win.zoom->currentText(), QStringLiteral("100"));
    wheelZoom(win);
    QCOMPARE(win.canvas->getScale(), 1.0);
    QCOMPARE(win.zoom->currentText(), QStringLiteral("100"));
    win.openPathFromOS(guiTestImage());
    QTRY_VERIFY(win.canvas->hasImage());
    QVERIFY(win.zoom->isEnabled());
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.emptyCanvas.gui.moc"
