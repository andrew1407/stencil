// MainWindow GUI e2e — A new project never expires (expiresAt 0, browser core/project/meta/projectMeta.js): no
// week is stamped on it, and its refresh period stays the one an expiry would use once the user sets one.
// The expiry sweep passes over the project a window has open.
#include "../../MainWindow.gui.hpp"

#include "generatedPictures.hpp"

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

  // A reply picture saved as a new local project is a new project too (browser copy/picture.js): with a
  // week on it, the projects sweep would delete it unasked once left unopened.
  void aSavedReplyPictureNeverExpires() {
    MainWindow win(nullptr, false);
    stencil::llm::ReplyPicture pic;
    pic.image = QImage(64, 48, QImage::Format_RGB32);
    pic.image.fill(Qt::red);
    pic.mediaType = QStringLiteral("image/png");
    bool saved = false;
    QString name;
    win.projectHost.copy.savePicture(pic, QStringLiteral("reply"), QString(), QString(), false,
                                     [&](bool ok, QString n) { saved = ok; name = n; });
    QVERIFY(saved);
    const stencil::gui::Project* pr = nullptr;
    for (const auto& p : win.projectHost.projectList)
      if (QString::fromStdString(p.meta.name) == name) pr = &p;
    QVERIFY(pr);
    QCOMPARE(pr->meta.expiresAt, 0LL);
  }

  // The sweep removes an expired project nobody has open, never the one this window holds.
  void theSweepKeepsTheOpenProject() {
    MainWindow win(nullptr, false);
    QVERIFY(openLoaded(win)->hasImage());
    win.projectHost.createLocalProject(QStringLiteral("open-one"), false);
    const QString openId = win.projectHost.activeProjectId;
    stencil::gui::Project stale;
    stale.meta.id = "p_stale_sweep";
    stale.meta.name = "stale";
    stale.meta.expiresAt = 1;
    win.projectHost.projectList.push_back(stale);
    win.projectHost.findProject(openId.toStdString())->meta.expiresAt = 1;
    win.projectHost.flows.sweepExpiredProjects();
    QVERIFY(win.projectHost.findProject(openId.toStdString()));
    QVERIFY(!win.projectHost.findProject("p_stale_sweep"));
    QCOMPARE(win.projectHost.activeProjectId, openId);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.projectNeverExpires.gui.moc"
