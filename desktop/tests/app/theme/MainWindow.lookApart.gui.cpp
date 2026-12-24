// MainWindow GUI e2e — Sync visuals across windows off, the default (Settings::syncVisuals): a look changed in one window
// stays in it and its dialogs, a skin too; the next window opens in the look last chosen, an incognito one's is its alone.
#include "../../MainWindowLook.gui.hpp"

#include <QCheckBox>
#include <QMenu>
#include <QScopeGuard>
#include <cstring>

namespace support = stencil::support;
using stencil::gui::Settings;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  std::unique_ptr<MainWindow> a, b;
  void openTwo() {
    a = std::make_unique<MainWindow>(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(*a));
    a->applySettings(plain(), /*persist=*/true);
    b = std::make_unique<MainWindow>(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(*b));
  }
  static void skinRows() { for (const auto& n : support::SKIN_NAMES) QTest::newRow(n.name) << int(n.skin); }
  void closeTwo() {
    b.reset();
    a.reset();
    dropSkin();
    MainWindow last(nullptr, /*restoreLast=*/false);
    last.applySettings(plain(), /*persist=*/true);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() { closeTwo(); }

  void itIsOffByDefaultAndTheWindowsShareNothingToSplit() {
    QVERIFY(!Settings().syncVisuals);
    openTwo();
    QVERIFY(!support::LookRooms::isSplit());
    QCOMPARE(a->styleSheet(), QString());   // one look: it is on the application, as ever
    QVERIFY(!qApp->styleSheet().isEmpty());
  }

  void aLookChangedInOneWindowStaysInIt() {
    openTwo();
    const Settings before = b->settings;
    const Read was = readIn(b.get());
    const QColor ground = groundOf(*b);
    a->applySettings(dressed(a->settings), /*persist=*/true);
    QCoreApplication::processEvents();
    QVERIFY(stencil::gui::isSameLook(b->settings, before));
    QVERIFY2(readIn(b.get()) == was, "what the other window's own code reads");
    QCOMPARE(groundOf(*b), ground);
    QVERIFY(!b->painted.dark && b->painted.accent == before.accentColor);
    const Read now = readIn(a.get());
    QCOMPARE(now.motion, support::MotionMode::WATER);
    QCOMPARE(now.drawing, support::DrawingStyle::NEON);
    QCOMPARE(now.speed, 0.8);
    QCOMPARE(now.consoleSpeed, 0.9);
    QVERIFY(now.multiWindow && !now.hoverPreview && a->painted.dark);
    QVERIFY(groundOf(*a) != ground);
    QVERIFY2(a->styleSheet() != b->styleSheet() && qApp->styleSheet().isEmpty(), "each window under its own sheet");
    b->applyTheme(/*keyed=*/false);   // a restyle of one leaves the other's alone
    QVERIFY(readIn(a.get()) == now);
    QVERIFY(groundOf(*a) != groundOf(*b));
  }

  void aDialogAndAMenuWearTheirOwnWindowsLook() {
    openTwo();
    a->settings.themeMode = QStringLiteral("dark");
    a->applySettings(a->settings, true);
    stencil::gui::SettingsDialog inA(a->settings, a.get()), inB(b->settings, b.get());
    QMenu menuA(a.get()), menuB(b.get());
    menuA.addAction(QStringLiteral("One")), menuB.addAction(QStringLiteral("One"));
    inA.show(), inB.show();
    menuA.popup(QPoint(10, 10));
    menuA.hide();
    menuB.popup(QPoint(10, 10));
    menuB.hide();
    QVERIFY(groundOf(inA).lightness() < 128 && groundOf(menuA).lightness() < 128);
    QVERIFY(groundOf(inB).lightness() > 128 && groundOf(menuB).lightness() > 128);
    QCOMPARE(inA.grab().toImage().pixelColor(inA.width() / 2, 4).lightness() < 128, true);
    QCOMPARE(inB.grab().toImage().pixelColor(inB.width() / 2, 4).lightness() > 128, true);
  }

  void theLastLookChosenIsTheNextWindowsAndACloseDoesNotTakeItBack() {
    openTwo();
    a->applySettings(dressed(a->settings), true);
    b->close();   // saves its own settings, its look untouched
    b.reset();
    QCOMPARE(stencil::gui::fileStore::loadSettings().accentColor, QString("pink"));
    MainWindow next(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(next));
    QVERIFY(next.painted.dark && stencil::gui::isSameLook(next.settings, a->settings));
    QVERIFY(readIn(&next) == readIn(a.get()));
    next.settings.accentColor = QStringLiteral("green");
    next.applySettings(next.settings, true);
    QCOMPARE(a->painted.accent, QString("pink"));
  }

  void aSkinStaysInItsWindow_data() {
    QTest::addColumn<int>("skin");
    skinRows();
  }

  void aSkinStaysInItsWindow() {
    QFETCH(int, skin);
    openTwo();
    const Read was = readIn(b.get());
    const QFont face = b->font();
    const QImage bare = b->grab().toImage();
    a->parts.theme.toggleSkin(support::Skin(skin), /*entered=*/false);
    QCoreApplication::processEvents();
    QCOMPARE(int(readIn(a.get()).skin), skin);
    QVERIFY(readIn(b.get()) == was);
    QCOMPARE(b->font().family(), face.family());
    QCOMPARE(b->grab().toImage(), bare);   // no filter, sheet, font or style of the skin reaches it
    Settings on = a->settings;
    on.syncVisuals = true;
    a->applySettings(on, true);
    QCOMPARE(int(readIn(b.get()).skin), skin);
    b->parts.theme.toggleSkin(support::Skin(skin), /*entered=*/false);   // off again, from the other window
    QCOMPARE(int(readIn(a.get()).skin), int(support::Skin::DEFAULT));
  }

  // The sheet, palette, font and style on one window draw what they draw on the application.
  void aLookOfItsOwnPaintsAsTheSharedOneDoes_data() {
    QTest::addColumn<int>("skin");
    QTest::newRow("none") << int(support::Skin::DEFAULT);
    skinRows();
  }
  void aLookOfItsOwnPaintsAsTheSharedOneDoes() {
    QFETCH(int, skin);
    // A field's caret blinks by the clock, so two shots could catch it lit and unlit.
    const auto blink = qScopeGuard([was = QApplication::cursorFlashTime()] { QApplication::setCursorFlashTime(was); });
    QApplication::setCursorFlashTime(0);
    openTwo();
    Settings s = dressed(a->settings);
    s.syncVisuals = true;
    a->applySettings(s, true);
    if (support::Skin(skin) != support::Skin::DEFAULT) a->parts.theme.toggleSkin(support::Skin(skin), /*entered=*/false);
    const auto shots = [this] {
      a->applySettings(a->settings, /*persist=*/false);   // a sibling's echo refills the canvas ground, one look or two
      const support::LookScope scope(a.get());            // as the handler that opens it runs
      stencil::gui::SettingsDialog dlg(a->settings, a.get());
      dlg.show();
      QTest::qWait(400);   // the skins' icons cross over
      (void)QTest::qWaitFor([&dlg] { return isGlyphAtRest(dlg, "drawAnimCombo") && isGlyphAtRest(dlg, "motionModeCombo"); });
      return restedShots({a.get(), &dlg});
    };
    const QList<QImage> shared = shots();
    s = b->settings;
    s.syncVisuals = false;
    b->applySettings(s, true);
    s.themeMode = QStringLiteral("light");
    s.accentColor = QStringLiteral("green");
    b->applySettings(s, true);
    QVERIFY(support::LookRooms::isSplit() && !a->styleSheet().isEmpty());
    a->settings.syncVisuals = false;
    const QList<QImage> own = shots();
    QCOMPARE(own[0], shared[0]);
    // The dialog's own switch reads off now: its box alone may differ.
    QCOMPARE(own[1].size(), shared[1].size());
    int apart = 0;
    for (int y = 0; y < own[1].height(); ++y) apart += std::memcmp(own[1].constScanLine(y), shared[1].constScanLine(y), size_t(own[1].bytesPerLine())) != 0;
    QVERIFY2(apart <= 24, qPrintable(QStringLiteral("%1 lines of the dialog differ").arg(apart)));
  }

  void anIncognitoWindowsLookIsItsAlone() {
    openTwo();
    b->projectHost.incognito = true;
    b->applySettings(dressed(b->settings), true);
    QVERIFY(!a->painted.dark && b->painted.dark);
    QCOMPARE(stencil::gui::fileStore::loadSettings().themeMode, QString("light"));
    MainWindow next(nullptr, /*restoreLast=*/false);
    QVERIFY2(!next.painted.dark && readIn(&next) == readIn(a.get()), "nor what the next window opens in");
  }

  // One window left is one look again: on the application, where a dialog and a parentless popup find it.
  void aCloseGivesTheApplicationTheLookThatIsLeft() {
    openTwo();
    a->applySettings(dressed(a->settings), true);
    QVERIFY(qApp->styleSheet().isEmpty());
    b.reset();
    QVERIFY(a->styleSheet().isEmpty() && !qApp->styleSheet().isEmpty());
    stencil::gui::SettingsDialog dlg(a->settings, a.get());
    QMenu loose;
    loose.addAction(QStringLiteral("One"));
    dlg.show();
    loose.popup(QPoint(10, 10));
    QVERIFY(groundOf(*a).lightness() < 128 && groundOf(dlg).lightness() < 128 && groundOf(loose).lightness() < 128);
  }

  // Two windows in one skin, each a look of its own: closing one leaves the other's skin on it.
  void aCloseLeavesASiblingsSkinAlone() {
    openTwo();
    a->parts.theme.toggleSkin(support::Skin::VICE, /*entered=*/false);
    b->parts.theme.toggleSkin(support::Skin::VICE, /*entered=*/false);
    a->applySettings(dressed(a->settings), true);   // the last look chosen, so the other's goes with its window
    QVERIFY(support::LookRooms::isSplit());
    const auto insets = [this] {
      int worn = 0;
      for (const QWidget* w : a->findChildren<QWidget*>()) worn += w->property("vcWornMargins").isValid();
      return worn;
    };
    const int worn = insets();
    QVERIFY(worn > 0);
    const support::LookScope scope(a.get());
    b.reset();
    QCOMPARE(insets(), worn);
    QCOMPARE(int(readIn(a.get()).skin), int(support::Skin::VICE));
  }

  // A count back to where it was: no room, filter or stamp outlives its window.
  void nothingOutlivesTheWindows() {
    openTwo();
    a->applySettings(dressed(a->settings), true);
    b.reset();
    QVERIFY(!support::LookRooms::isSplit());
    QCOMPARE(int(support::detail::windowRooms().size()), 1);
    a.reset();
    QCOMPARE(int(support::detail::windowRooms().size()), 0);
    QVERIFY(!support::detail::lookState().scoped);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.lookApart.gui.moc"
