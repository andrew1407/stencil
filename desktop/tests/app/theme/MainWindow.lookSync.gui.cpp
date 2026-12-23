// MainWindow GUI e2e — Sync visuals across windows on (Settings::syncVisuals): every window and open dialog wears one look
// and follows it from either side, field by field, and off each keeps what it wears; what is no look (units, notices, the
// menu bar) is every window's either way. Browser twin: tests/ui/bindings/lookFollow.test.js.
#include "../../MainWindowLook.gui.hpp"

#include <QCheckBox>
#include <QMenu>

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

  // Each field alone, so none rides on another's change.
  void eachFieldAloneStaysOrFollows_data() {
    QTest::addColumn<int>("field");
    int n = 0;
    stencil::gui::eachLookField([&n](auto) { QTest::addRow("field %d", n) << n; ++n; });
    QCOMPARE(n, 20);
  }

  void eachFieldAloneStaysOrFollows() {
    QFETCH(int, field);
    openTwo();
    for (const bool synced : {false, true}) {
      a->applySettings(plain(), true);
      a->settings.syncVisuals = synced;
      a->applySettings(a->settings, true);
      const Settings before = b->settings, all = dressed(a->settings);
      Settings one = a->settings;
      int n = 0;
      stencil::gui::eachLookField([&](auto f) { if (n++ == field) one.*f = all.*f; });
      QVERIFY(!stencil::gui::isSameLook(one, a->settings));
      a->applySettings(one, true);
      if (synced) QVERIFY(stencil::gui::isSameLook(b->settings, a->settings));
      else QVERIFY(stencil::gui::isSameLook(b->settings, before));
    }
  }

  void turnedOnEveryWindowTakesTheLookAndKeepsFollowing() {
    openTwo();
    a->applySettings(dressed(a->settings), true);
    stencil::gui::SettingsDialog open(b->settings, b.get());
    open.show();
    auto* box = open.findChild<QCheckBox*>(QStringLiteral("syncLookCheck"));
    QVERIFY(box && !box->isChecked());
    Settings on = a->settings;
    on.syncVisuals = true;
    a->applySettings(on, true);
    QVERIFY(!support::LookRooms::isSplit());
    QVERIFY(b->settings.syncVisuals && stencil::gui::isSameLook(a->settings, b->settings));
    QVERIFY(readIn(a.get()) == readIn(b.get()));
    QVERIFY(b->painted.dark && b->painted.accent == QLatin1String("pink"));
    QVERIFY2(b->styleSheet().isEmpty() && !qApp->styleSheet().isEmpty(), "one sheet again, on the application");
    QCOMPARE(groundOf(*a), groundOf(*b));
    QVERIFY2(box->isChecked(), "a dialog open over the other window follows");
    QVERIFY(stencil::gui::isSameLook(open.result(), a->settings));
    b->settings.accentColor = QStringLiteral("blue");
    b->applySettings(b->settings, true);
    QCOMPARE(a->painted.accent, QString("blue"));   // from either window
    QCOMPARE(open.palette().color(QPalette::WindowText), b->palette().color(QPalette::WindowText));
  }

  void turnedOffEachKeepsWhatItWears() {
    openTwo();
    Settings s = dressed(a->settings);
    s.syncVisuals = true;
    a->applySettings(s, true);
    s.syncVisuals = false;
    a->applySettings(s, true);
    QVERIFY(!b->settings.syncVisuals && b->painted.dark);
    a->settings.themeMode = QStringLiteral("light");
    a->applySettings(a->settings, true);
    QVERIFY(!a->painted.dark && b->painted.dark);
    QCOMPARE(b->settings.themeMode, QString("dark"));
  }

  void whatIsNoLookIsEveryWindowsEitherWay() {
    openTwo();
    stencil::gui::SettingsDialog open(b->settings, b.get());
    for (const bool synced : {false, true}) {
      Settings s = a->settings;
      s.notifyChannel = synced ? QStringLiteral("toast") : QStringLiteral("system");
      s.syncVisuals = synced;
      s.units = synced ? QStringLiteral("cm") : QStringLiteral("mm");
      s.pairAccess = synced ? QStringLiteral("view") : QStringLiteral("edit");
      s.showPoints = synced;
      s.nativeMenuBar = synced;
      s.accentColor = synced ? QStringLiteral("green") : QStringLiteral("pink");
      a->applySettings(s, true);
      QCOMPARE(b->settings.units, s.units);
      QCOMPARE(b->settings.pairAccess, s.pairAccess);
      QCOMPARE(b->settings.showPoints, s.showPoints);
      QCOMPARE(b->settings.nativeMenuBar, s.nativeMenuBar);
      const Settings shown = open.result();   // a dialog open over the other window hands none of it back stale
      QCOMPARE(shown.notifyChannel, s.notifyChannel);
      QCOMPARE(shown.pairAccess, s.pairAccess);
      QCOMPARE(shown.nativeMenuBar, s.nativeMenuBar);
    }
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.lookSync.gui.moc"
