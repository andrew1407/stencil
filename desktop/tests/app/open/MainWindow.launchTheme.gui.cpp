// MainWindow GUI e2e — a launch URI's theme is a theme the user chose: it ends a skin's forced
// theme, as picking one in Settings does, and lands in the window's settings.
#include "../../MainWindow.gui.hpp"
#include "launchOptions.hpp"
#include "../../../src/support/skinPrefs.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() { stencil::support::clearForcedDark(); }

  void aLaunchThemeEndsAForcedTheme() {
    MainWindow win(nullptr, false);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    stencil::gui::Settings light = win.settings;
    light.themeMode = QStringLiteral("light");
    win.applySettings(light, false);
    stencil::support::setForcedDark(true);
    stencil::gui::LaunchOptions opts;
    opts.hasTheme = true;
    opts.theme = QStringLiteral("dark");
    win.applyLaunchOptions(opts);
    QCOMPARE(win.settings.themeMode, QStringLiteral("dark"));
    QVERIFY2(!stencil::support::forcedDark().has_value(), "the launch theme left the skin's forced theme on");
    beat();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.launchTheme.gui.moc"
