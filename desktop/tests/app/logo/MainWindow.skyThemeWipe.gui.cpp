// MainWindow GUI e2e — a theme flip under a skin with a moving sky (creed's sea, playstencil's wave, feelstencil's
// light) wipes the new look in over a photograph of the old one: the sky in that photograph is the face being left,
// never the new one under the old words. Browser twin: motion/surface/themeSwap.js, which snapshots before the flip.
#include "../../MainWindowSkin.gui.hpp"

using namespace stencil::guitest;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void theOldFaceStandsUntilTheWipeReachesIt_data() {
    QTest::addColumn<QString>("word");
    QTest::newRow("feelstencil") << "feelstencil";
    QTest::newRow("playstencil") << "playstencil";
    QTest::newRow("creed") << "creed";
  }
  void theOldFaceStandsUntilTheWipeReachesIt() {
    QFETCH(QString, word);
    const auto moving = withMotion();
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    win.activateWindow();
    type(win, word);
    QTest::qWait(1200);
    const QImage before = win.grab().toImage();
    win.parts.theme.toggleTheme();
    const QImage first = win.grab().toImage();   // no frame has ticked: the photograph covers the window
    int same = 0, n = 0;
    for (int y = 0; y < before.height(); y += 7)
      for (int x = before.width() * 7 / 10; x < before.width(); x += 7, ++n)
        if (before.pixel(x, y) == first.pixel(x, y)) ++same;
    QVERIFY2(same * 10 >= n * 9, qPrintable(QString("the far side still wears the old face: %1 of %2 alike").arg(same).arg(n)));
    QTest::qWait(1200);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.skyThemeWipe.gui.moc"
