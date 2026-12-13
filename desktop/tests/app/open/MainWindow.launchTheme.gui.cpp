// MainWindow GUI e2e — a launch URI's theme is a theme the user chose: it ends a skin's forced
// theme, as picking one in Settings does, and lands in the window's settings. And a link's token
// for a saved server is asked about before the window connects as that identity.
#include "../../MainWindow.gui.hpp"
#include "launchOptions.hpp"
#include "connectionStore.hpp"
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

  // contracts/launch §2: a token other than the saved one is asked about; declined, nothing connects
  // and the saved credential stays. (Agreed, ConnectionManager::connectSessionOnlyAsync takes over:
  // tests/net/serverAuthSessionOnly.headless.cpp.)
  void aLinkTokenOtherThanTheSavedOneAsksFirst() {
    if (qApp->platformName() != QLatin1String("offscreen"))
      QSKIP("answering a modal confirm needs the offscreen platform");
    const QString url = QStringLiteral("http://127.0.0.1:9");
    stencil::net::connectionStore::saveServers({{url, QStringLiteral("mine"), {}}});
    MainWindow win(nullptr, false);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QString asked;
    QTimer watch;
    watch.setInterval(5);
    connect(&watch, &QTimer::timeout, &watch, [&asked] {
      QWidget* m = QApplication::activeModalWidget();
      if (!m || m->objectName() != QLatin1String("stencilConfirmModal")) return;
      for (QLabel* l : m->findChildren<QLabel*>()) asked += l->text() + QLatin1Char('\n');
      for (QPushButton* b : m->findChildren<QPushButton*>())
        if (b->text() == QLatin1String("Cancel")) { b->click(); return; }
    });
    watch.start();
    win.projects().flows.connectLaunch(url, QStringLiteral("theirs"));
    watch.stop();
    QVERIFY2(asked.contains(QLatin1String("with a token other than the one saved for it")),
             qPrintable(QStringLiteral("no token question, saw: ") + asked));
    QVERIFY2(!win.ensureConnections()->find(url), "a declined link token still connected");
    const auto back = stencil::net::connectionStore::loadSavedServers();
    QVERIFY(back.size() == 1 && back[0].token == QLatin1String("mine"));
    stencil::net::connectionStore::saveServers({});
    beat();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.launchTheme.gui.moc"
