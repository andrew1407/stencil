// MainWindow GUI e2e — A skin change floods in the motion it LANDS on, never the one it leaves (browser
// motion/surface/themeSwapPlay.js `mode`): on, the skin's own look motion; a switch, the incoming skin's; off, the
// user's own given back; a landing on None plays no flood at all.
#include "../../MainWindow.gui.hpp"
#include "skinPrefs.hpp"

#include <QApplication>

#include <optional>

namespace support = stencil::support;
using Shape = ThemeSwapOverlay::Shape;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  // The flood playing over the window now, or null when the change played none.
  static ThemeSwapOverlay* flood(MainWindow& win) {
    for (QWidget* w : win.findChildren<QWidget*>(QString::fromLatin1(ThemeSwapOverlay::OBJECT_NAME), Qt::FindDirectChildrenOnly))
      if (w->isVisible()) return static_cast<ThemeSwapOverlay*>(w);
    return nullptr;
  }
  static bool landed(MainWindow& win) {
    return QTest::qWaitFor([&win] {
      return win.findChildren<QWidget*>(QString::fromLatin1(ThemeSwapOverlay::OBJECT_NAME), Qt::FindDirectChildrenOnly).isEmpty();
    }, 6000);
  }
  static void bootAs(MainWindow& win, const QString& motion) {
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    openLoaded(win);   // a picture up: no skin scene opens over the case
    win.settings.motionMode = motion;
    win.applySettings(win.settings, /*persist=*/true);
    QVERIFY(landed(win));
  }
  // `step` changes the skin; the flood it plays must be `shape` (null: none at all).
  template <class F>
  static void expectFlood(MainWindow& win, const char* what, F step, std::optional<Shape> shape) {
    step();
    ThemeSwapOverlay* fx = flood(win);
    if (!shape) QVERIFY2(!fx, qPrintable(QStringLiteral("%1 played a flood on a landing with no motion").arg(what)));
    else {
      QVERIFY2(fx, qPrintable(QStringLiteral("%1 played no flood").arg(what)));
      QVERIFY2(fx->wipeShape() == *shape, qPrintable(QStringLiteral("%1 flooded in the motion it left (shape %2, wanted %3)")
                                                         .arg(what).arg(int(fx->wipeShape())).arg(int(*shape))));
    }
    QVERIFY(landed(win));
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() { stencil::gui::fileStore::saveSkin({}); }

  // Webcore's motion is None, retrowave's and vice's Neon: the flood follows where the change lands.
  void webcoreAndTheNeonSkinsFloodWhereTheyLand() {
    const auto motion = withMotion();
    MainWindow win(nullptr, /*restoreLast=*/false);
    bootAs(win, QStringLiteral("water"));
    auto& t = win.parts.theme;
    expectFlood(win, "water → webcore", [&] { t.toggleWebcore(); }, std::nullopt);
    expectFlood(win, "webcore → retrowave", [&] { t.toggleRetrowave(); }, Shape::NEON);
    expectFlood(win, "retrowave → webcore", [&] { t.toggleWebcore(); }, std::nullopt);
    expectFlood(win, "webcore → vice", [&] { t.toggleVice(); }, Shape::NEON);
    expectFlood(win, "vice → webcore", [&] { t.toggleWebcore(); }, std::nullopt);
    expectFlood(win, "webcore off → the user's water", [&] { t.toggleWebcore(); }, Shape::RING);
    QVERIFY(!support::isWebcore());
    QCOMPARE(win.settings.motionMode, QStringLiteral("water"));
  }

  // Aqua's motion is Sliding: into vice floods Neon, back into aqua its slide, and off gives the user's own.
  void aquaAndViceFloodTheIncomingSkinsMotion() {
    const auto motion = withMotion();
    MainWindow win(nullptr, /*restoreLast=*/false);
    bootAs(win, QStringLiteral("none"));
    auto& t = win.parts.theme;
    expectFlood(win, "none → aqua", [&] { t.toggleAqua(); }, Shape::GENIE);
    expectFlood(win, "aqua → vice", [&] { t.toggleVice(); }, Shape::NEON);
    expectFlood(win, "vice → aqua", [&] { t.toggleAqua(); }, Shape::GENIE);
    expectFlood(win, "aqua off → the user's none", [&] { t.toggleAqua(); }, std::nullopt);
    QCOMPARE(win.settings.motionMode, QStringLiteral("none"));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.skinFlood.gui.moc"
