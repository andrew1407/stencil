// MainWindow GUI e2e — A new project never expires (expiresAt 0, browser core/project/meta/projectMeta.js): no
// week is stamped on it, and its refresh period stays the one an expiry would use once the user sets one.
#include "../../MainWindow.gui.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aNewProjectNeverExpires() {
    MainWindow win(nullptr, false);
    QVERIFY(openLoaded(win)->hasImage());
    win.projectHost.createLocalProject(QStringLiteral("kept"), false);
    const stencil::gui::Project* pr = win.projectHost.findProject(win.projectHost.activeProjectId.toStdString());
    QVERIFY(pr);
    QCOMPARE(pr->meta.expiresAt, 0LL);
    QCOMPARE(QString::fromStdString(pr->meta.refreshPeriod), QStringLiteral("week"));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.projectNeverExpires.gui.moc"
