// MainWindow GUI e2e — the Visual settings' Menu bar row (dialogs/settings/SettingsDialogMotionRows.cpp):
// a two-way select stored as `nativeMenuBar`, applied live on every open window, kept in step
// with View ▸ Use System Menu Bar both ways, a relaunch offered where a bar moves only so, and Reset All back to
// the system's. Shared ground: MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "SiblingWindows.hpp"

#include <QMenuBar>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // What the platform hosts when asked: offscreen has no system menu bar, cocoa does.
  static bool platformHostsABar() {
    QMenuBar probe;
    probe.setNativeMenuBar(true);
    return probe.isNativeMenuBar();
  }
  // Clicks `button` on the next window that asks, noting what it said in `said`.
  static void answer(const QString& button, QString* said) {
    QTimer::singleShot(0, [button, said] {
      for (int i = 0; i < 400; ++i) {
        if (auto* dlg = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
          for (QLabel* l : dlg->findChildren<QLabel*>()) *said += l->text() + QLatin1Char('\n');
          for (QAbstractButton* b : dlg->findChildren<QAbstractButton*>())
            if (QString(b->text()).remove('&') == button) return b->click();
        }
        QTest::qWait(5);
      }
    });
  }
  // Picks `key` in the open Visual settings window, as a user's pick (activated) does.
  static bool pick(const QString& key) {
    auto* dlg = qobject_cast<stencil::gui::SettingsDialog*>(QApplication::activeModalWidget());
    auto* combo = dlg ? dlg->findChild<QComboBox*>(QStringLiteral("menuBarCombo")) : nullptr;
    if (!combo) return false;
    const int at = combo->findData(key);
    combo->setCurrentIndex(at);
    emit combo->activated(at);
    return at >= 0;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  // Each case starts on the system's bar: a case that picks the window's stores it, and the next run reads it.
  void init() {
    stencil::gui::Settings s = stencil::gui::fileStore::loadSettings();
    s.nativeMenuBar = true;
    stencil::gui::fileStore::saveSettings(s);
  }

  void theRowMovesTheBarLiveOnEveryWindow() {
#ifdef Q_OS_WIN
    QSKIP("Windows has no system menu bar: the row is left out with the View action");
#endif
    MainWindow a(nullptr, /*restoreLast=*/false);
    MainWindow b(nullptr, /*restoreLast=*/false);
    for (MainWindow* w : {&a, &b}) {
      w->resize(1000, 700);
      w->show();
      QVERIFY(QTest::qWaitForWindowExposed(w));
    }
    QVERIFY2(a.settings.nativeMenuBar && a.acts.nativeMenuBar->isChecked(), "the platform's own bar by default");
    const bool hosts = platformHostsABar();

    bool picked = false, combo = false, tipLive = false;
    QString firstLabel;
    // Looked for until it is up, then left its 200 ms to land: one fixed look missed a slow open, nothing
    // rejected the window and exec() never returned.
    QTimer probe;
    connect(&probe, &QTimer::timeout, &a, [&] {
      auto* settings = qobject_cast<stencil::gui::SettingsDialog*>(QApplication::activeModalWidget());
      if (!settings) return;
      probe.stop();
      QTimer::singleShot(200, settings, [&, settings] {
        if (auto* c = settings->findChild<QComboBox*>(QStringLiteral("menuBarCombo"))) {
          combo = c->currentData().toString() == QLatin1String("system") && c->count() == 2;
          firstLabel = c->itemText(0);
          tipLive = !c->toolTip().isEmpty() && !c->toolTip().contains("restart");
        }
        picked = pick(QStringLiteral("window"));
        settings->reject();
      });
    });
    probe.start(25);
    a.parts.dialogs.openSettings();
    QVERIFY2(combo, "the Menu bar row is a two-way select showing the stored placement");
    QCOMPARE(firstLabel, QString("System menu bar"));
    QVERIFY2(tipLive, "it applies live: no restart in the tip");
    QVERIFY(picked);
    for (MainWindow* w : {&a, &b}) {
      QVERIFY2(!w->settings.nativeMenuBar, "the pick reaches every open window");
      QVERIFY2(!w->acts.nativeMenuBar->isChecked(), "…and its View menu check");
      QVERIFY2(!w->menuBar()->isNativeMenuBar(), "the bar moves into the window now, no restart");
      QTRY_VERIFY2(w->menuBar()->isVisible() && w->menuBar()->height() > 0, "the in-window bar shows");
      const QColor ground = w->menuBar()->grab().toImage().pixelColor(3, w->menuBar()->height() / 2);
      const QColor want = stencil::gui::themePalette(stencil::gui::resolveDark(w->settings.themeMode),
                                                     w->settings.accentColor).bgControls;
      QVERIFY2(qAbs(ground.red() - want.red()) + qAbs(ground.green() - want.green()) + qAbs(ground.blue() - want.blue()) < 12,
               qPrintable("the in-window bar wears the theme: " + ground.name() + " vs " + want.name()));
    }
    QVERIFY2(!stencil::gui::fileStore::loadSettings().nativeMenuBar, "the pick is stored");

    // The View action is the other door: it moves the bar back and the row reads it.
    a.acts.nativeMenuBar->setChecked(true);
    for (MainWindow* w : {&a, &b}) {
      QVERIFY(w->settings.nativeMenuBar);
      QVERIFY(w->acts.nativeMenuBar->isChecked());
      QCOMPARE(w->menuBar()->isNativeMenuBar(), hosts);
    }
    QVERIFY(stencil::gui::fileStore::loadSettings().nativeMenuBar);
    stencil::gui::SettingsDialog dlg(b.settings, &b);
    QCOMPARE(dlg.findChild<QComboBox*>(QStringLiteral("menuBarCombo"))->currentData().toString(), QString("system"));
    beat();
  }

  // Where Qt cannot move a shown bar (a Linux bar exported over DBus) the pick is kept and a relaunch offered:
  // Later leaves the bar where it stands, Relaunch now closes every window to start the app again.
  void aBarThatMovesOnlyOnARelaunchOffersOne() {
#ifdef Q_OS_WIN
    QSKIP("Windows has no system menu bar");
#endif
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 700);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.parts.menuBuilder.barMovesLive = [] { return false; };
    const bool stood = win.menuBar()->isNativeMenuBar();
    QString asked;
    win.acts.nativeMenuBar->setChecked(false);   // the offer is queued: answered once it is up
    answer(QStringLiteral("Later"), &asked);
    QTRY_VERIFY2(asked.contains("Relaunch Stencil now"), qPrintable(asked));
    QVERIFY2(!win.settings.nativeMenuBar && !stencil::gui::fileStore::loadSettings().nativeMenuBar, "the pick is kept");
    QCOMPARE(win.menuBar()->isNativeMenuBar(), stood);
    QVERIFY(!stencil::gui::SiblingWindows::relaunchRequested());
    win.acts.nativeMenuBar->setChecked(true);   // back where the bar stands: nothing to offer
    asked.clear();
    win.acts.nativeMenuBar->setChecked(false);
    answer(QStringLiteral("Relaunch now"), &asked);
    QTRY_VERIFY2(stencil::gui::SiblingWindows::relaunchRequested() && !win.isVisible(), "every window closes to relaunch");
    QVERIFY(asked.contains("Relaunch Stencil now"));
  }

  // Reset All puts the row back to the system's bar, as its double-click does.
  void resetAllReturnsTheSystemBar() {
#ifdef Q_OS_WIN
    QSKIP("Windows has no Menu bar row");
#endif
    MainWindow win(nullptr, /*restoreLast=*/false);
    stencil::gui::Settings odd = win.settings;
    odd.nativeMenuBar = false;
    odd.toolbarLayout = QStringLiteral(R"({"sections":[{"id":"history","title":"Mine","items":[{"id":"undo","hidden":true}]}]})");
    stencil::gui::SettingsDialog dlg(odd, &win);
    QCOMPARE(dlg.findChild<QComboBox*>(QStringLiteral("menuBarCombo"))->currentData().toString(), QString("window"));
    dismissModal(QStringLiteral("Reset"));
    for (QPushButton* b : dlg.findChildren<QPushButton*>())
      if (b->text() == QLatin1String("Reset All")) b->click();
    QVERIFY(dlg.result().nativeMenuBar);
    QVERIFY2(dlg.result().toolbarLayout.isEmpty(), "and the top menu look is back to the default");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.menuBarRow.gui.moc"
