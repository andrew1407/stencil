// MainWindow GUI e2e — retrowave's notices (browser css/retrowave/windows.css .notify-toast): the panel's night in the
// accent's tube, its light round it, the words in the skin's ink; a show's gold notice keeps its own dark words on gold.
#include "../../MainWindow.gui.hpp"
#include "Notifications.hpp"
#include "ToastStack.hpp"
#include "skinPrefs.hpp"
#include "theme.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/retrowave/tokens.hpp"

#include <QLabel>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() {
    if (stencil::support::isRetrowave()) stencil::support::applyRetrowaveLook(false);
    stencil::support::setSkin(stencil::support::Skin::DEFAULT);
  }

  void aNoticeIsANightPanelInTheTube() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.settings.themeMode = QStringLiteral("dark");
    win.applySettings(win.settings, /*persist=*/false);
    win.resize(1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QTest::keyClicks(QApplication::focusWidget() ? QApplication::focusWidget() : &win, QStringLiteral("retrowave"));
    QTest::qWait(500);
    QVERIFY(stencil::support::isRetrowave());
    win.notify->success(QStringLiteral("Saved"));
    QTest::qWait(400);
    QLabel* saved = nullptr;
    for (QLabel* t : win.findChildren<QLabel*>(QStringLiteral("toast")))
      if (t->property("stencilToastText").toString() == QLatin1String("Saved")) saved = t;
    QVERIFY(saved);
    const auto& t = stencil::support::retrowaveTokensNow(true);
    const QImage shot = saved->grab().toImage();
    const QColor fill = shot.pixelColor(shot.width() - qRound(6 * shot.devicePixelRatio()), shot.height() / 2);
    QVERIFY2(fill == t.panel, qPrintable(QStringLiteral("the notice's face is %1, not the panel's %2").arg(fill.name(), t.panel.name())));
    QVERIFY2(saved->styleSheet().contains(t.ink.name()), "the notice's words are not the skin's ink");
    QVERIFY2(saved->parentWidget()->findChild<QWidget*>(QStringLiteral("toastNeon")), "the notice has no light round it");
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.retrowaveToast.gui.moc"
