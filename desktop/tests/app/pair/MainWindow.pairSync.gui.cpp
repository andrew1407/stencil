// MainWindow GUI e2e — two paired windows keeping one picture of each project (contracts/pair §6a, §7): one
// Projects row per project each side, a host's row drawn paired by name never address, nothing of the pairing on
// disk, name, colour, description and keywords crossing both ways, a follow back and forth making no copies, a
// blank's recolour redrawn by the host and reaching the guest, and following off keeping edits flowing. Loopback.
#include "../../MainWindow.gui.hpp"
#include "ProjectsDialog.hpp"
#include "projectsRowChrome.hpp"

#include <QDirIterator>
#include <QListWidget>
#include "../remote/coEditGui.hpp"
#include "../../../src/app/pair/PairController.hpp"
#include "../../../src/app/pair/PairTarget.hpp"
#include "ProjectTransferController.hpp"

using namespace stencil::gui;
namespace pair = stencil::net::pair;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static bool waitFor(const std::function<bool()>& ready, int ms = 5000) {
    QElapsedTimer t;
    t.start();
    while (!ready() && t.elapsed() < ms) QTest::qWait(20);
    return ready();
  }

  // `host` shares its open local project (a white picture, or a blank); `guest` joins and follows it.
  static QString pairUp(MainWindow& host, MainWindow& guest, bool blank = false) {
    PairFollow::writeOn(true);
    host.show();
    guest.show();
    if (blank) host.parts.sourceOpener.createBlankImage(QColor("#ffffff"), 200, 150);
    else host.loadImageWithLayout(QImage::fromData(stencil::guitest::pngOf(Qt::white)), stencil::guitest::layoutOf({}));
    if (!blank) host.projectHost.createLocalProject(QStringLiteral("shared %1").arg(QDateTime::currentMSecsSinceEpoch()), false);
    const QString id = host.projectHost.activeProjectId;
    bool hosted = false, joined = false;
    host.pairing->host({}, [&hosted](bool ok, QString) { hosted = ok; });
    if (!waitFor([&hosted] { return hosted; })) return QString();
    const auto [hostEnd, guestEnd] = pair::loopbackPair(nullptr);
    pair::PairHost::LinkOptions opts;
    opts.access = [] { return QStringLiteral("edit"); };   // an editor guest, as an edit invite makes it
    opts.secret = QStringLiteral("sync-secret");
    host.pairing->addGuestLink(hostEnd, opts);
    guest.pairing->join(guestEnd, opts.secret, [&joined](bool ok, QString) { joined = ok; });
    if (!waitFor([&joined] { return joined; })) return QString();
    return waitFor([&] { return guest.remote.session->getLink().id == id && guest.canvas->hasImage(); }) ? id : QString();
  }

  // The rows `dlg` shows once its server listings have answered.
  static QList<QListWidgetItem*> listedRows(ProjectsDialog& dlg) {
    auto* list = dlg.findChild<QListWidget*>(QStringLiteral("projectsList"));
    const auto loading = [list] { return !list->findItems(QStringLiteral("Loading shared projects…"), Qt::MatchExactly).isEmpty(); };
    waitFor([&] { return !loading(); });
    QTest::qWait(600);   // a listing's thumbnails and a second poll settle
    QList<QListWidgetItem*> rows;
    for (int i = 0; i < list->count(); ++i)
      if (!list->item(i)->data(Qt::UserRole).isNull()) rows << list->item(i);
    return rows;
  }

 private slots:
  // An earlier run's projects would list beside this one's.
  void initTestCase() {
    QVERIFY(QDir(fileStore::stateDir()).removeRecursively() && QDir().mkpath(fileStore::stateDir()));
    prepareGuiTestCase();
  }

  void eachSideListsOneRowPerProject() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    const QString id = pairUp(host, guest);
    QVERIFY(!id.isEmpty());
    const QString address = guest.pairing->state().address;
    ProjectsDialog hostDlg(host.projectHost.projectList, QDateTime::currentMSecsSinceEpoch(), host.remote.conns());
    hostDlg.setPair(pairTarget::projectsPair(host.pairing.get()));
    hostDlg.show();
    int hostRows = 0;
    for (QListWidgetItem* it : listedRows(hostDlg)) {
      hostRows += it->data(Qt::UserRole).toString() == id;
      QVERIFY2(it->data(PAIRED_ROLE).isNull(), "the host's own projects stay plain local rows");
    }
    QCOMPARE(hostRows, 1);

    guest.loadImageWithLayout(QImage::fromData(stencil::guitest::pngOf(Qt::gray)), stencil::guitest::layoutOf({}));
    guest.projectHost.createLocalProject(QStringLiteral("mine"), false);
    const QString mine = guest.projectHost.activeProjectId;
    const qsizetype before = host.pairing->session()->store()->ids().size();
    guest.projectTransfer->moveLocalProjectToServer(address, mine, /*keepLocal=*/true);
    QVERIFY(waitFor([&] { return host.pairing->session()->store()->ids().size() == before + 1 && guest.pairing->links.all().contains(mine); }));
    const QString onHost = guest.pairing->links.all().value(mine);
    QVERIFY2(waitFor([&] { const Project* p = host.projectHost.findProject(onHost.toStdString()); return p && p->meta.hasImage && !QImage(p->imagePath).isNull(); }),
             "a project a guest saves to the host becomes one of the host's own, picture and all");
    // One process shares one project list: the guest's own storage is what the host does not hold.
    std::vector<Project> guestOwn;
    for (const Project& p : guest.projectHost.projectList)
      if (!host.pairing->session()->store()->has(QString::fromStdString(p.meta.id))) guestOwn.push_back(p);
    ProjectsDialog guestDlg(guestOwn, QDateTime::currentMSecsSinceEpoch(), guest.remote.conns());
    guestDlg.setPair(pairTarget::projectsPair(guest.pairing.get()));
    guestDlg.show();
    QList<QListWidgetItem*> named;
    for (QListWidgetItem* it : listedRows(guestDlg)) {
      if (it->data(Qt::UserRole + 3).toString() == QLatin1String("mine")) named << it;
      QVERIFY2(!it->text().contains(QLatin1String(".pair.invalid")), "no row names the pair address");
    }
    QCOMPARE(named.size(), 1);
    QCOMPARE(named.first()->data(Qt::UserRole + 1).toString(), address);
    QVERIFY2(named.first()->data(PAIRED_ROLE).toString().startsWith(QStringLiteral("Host · ")), "the row is drawn paired, by the host's name");
    QTest::qWait(500);
    QDirIterator files(fileStore::stateDir(), QDir::Files, QDirIterator::Subdirectories);
    while (files.hasNext()) {
      QFile f(files.next());
      QVERIFY2(!f.open(QIODevice::ReadOnly) || !f.readAll().contains(".pair.invalid"), qPrintable(f.fileName()));
    }
    QVERIFY2(!host.scroll->property("remoteEditing").toBool() && guest.scroll->property("remoteEditing").toBool(),
             "the host's own project wears no server frame; the guest's does");
    host.pairing->leave();
  }

  void metadataCrossesBothWays() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    const QString id = pairUp(host, guest);
    QVERIFY(!id.isEmpty());
    const QString address = guest.pairing->state().address;
    host.projectHost.flows.renameProjectById(id, QStringLiteral("Renamed on host"));
    QVERIFY2(waitFor([&] { return guest.remote.session->getLink().name == QLatin1String("Renamed on host"); }),
             "a host rename reaches the guest's editor");
    host.projectHost.flows.setProjectDescriptionById(id, QString(), QStringLiteral("host words"));
    QJsonObject project;
    QJsonValue layout;
    QVERIFY2(waitFor([&] { return host.pairing->session()->store()->get(id, project, layout) &&
                                  project.value("description").toString() == QLatin1String("host words"); }),
             "the host's description reaches the shared record through its own guest (§1)");
    QVERIFY2(!project.contains("source") && !project.contains("resource") && !project.contains("expiresAt"),
             "the shared record carries no picture's origin and no expiry, as the browser's");
    guest.projectHost.flows.setProjectColorById(id, address, QStringLiteral("#3366cc"));
    guest.projectHost.flows.setProjectKeywordsById(id, address, {QStringLiteral("alpha"), QStringLiteral("beta")});
    const auto local = [&] { return host.projectHost.findProject(id.toStdString()); };
    QVERIFY2(waitFor([&] { return local()->meta.color == "#3366cc" && local()->meta.keywords.size() == 2; }),
             "a guest's colour and keywords reach the host's own project");
    host.pairing->leave();
  }

  // The desktop opens a host's project straight from the host, so following never files copies.
  void followingBackAndForthMakesNoCopies() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    const QString a = pairUp(host, guest);
    QVERIFY(!a.isEmpty());
    host.loadImageWithLayout(QImage::fromData(stencil::guitest::pngOf(Qt::black)), stencil::guitest::layoutOf({}));
    host.projectHost.createLocalProject(QStringLiteral("second"), false);
    const QString b = host.projectHost.activeProjectId;
    const auto locals = guest.projectHost.projectList.size();   // one process: the host's list too
    for (int round = 0; round < 2; ++round) {
      QVERIFY(waitFor([&] { return guest.remote.session->getLink().id == b; }));
      host.projectHost.loadProjectIntoCanvas(a);
      QVERIFY(waitFor([&] { return guest.remote.session->getLink().id == a; }));
      host.projectHost.loadProjectIntoCanvas(b);
    }
    QCOMPARE(guest.projectHost.projectList.size(), locals);
    host.pairing->leave();
  }

  void aGuestRecolourIsRedrawnByTheHost() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    const QString id = pairUp(host, guest, /*blank=*/true);
    QVERIFY(!id.isEmpty());
    QVERIFY(waitFor([&] { return !guest.projectHost.docSource.blankColor.isEmpty(); }));
    const QColor fill("#ff0000");
    guest.projectHost.flows.applyBlankColor(fill);
    QCOMPARE(guest.canvas->getOriginalImage().pixelColor(5, 5), fill);   // shown at once
    QVERIFY2(waitFor([&] { return host.canvas->getOriginalImage().pixelColor(5, 5) == fill; }), "the host redraws its blank");
    QVERIFY(waitFor([&] { return host.projectHost.docSource.blankColor == fill.name(); }));
    QTest::qWait(400);   // every echo has landed
    QCOMPARE(guest.canvas->getOriginalImage().pixelColor(5, 5), fill);
    QCOMPARE(guest.projectHost.docSource.blankColor, fill.name());
    stencil::net::pair::PairFile stored;
    QVERIFY(host.pairing->session()->store()->getFile(id, QStringLiteral("original"), stored).isEmpty());
    QCOMPARE(QImage::fromData(stored.bytes).pixelColor(5, 5), fill);
    host.pairing->leave();
  }

  // The host's recolour replaces the shared blank's picture in place (§6a): the guest sees the new fill,
  // both keep it a recolourable blank, and no echo brings the old picture back.
  void aHostRecolourReachesTheGuest() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    const QString id = pairUp(host, guest, /*blank=*/true);
    QVERIFY(!id.isEmpty());
    const QColor fill("#3366cc");
    host.projectHost.flows.applyBlankColor(fill);
    QVERIFY2(waitFor([&] { return guest.canvas->getOriginalImage().pixelColor(5, 5) == fill; }), "the guest reloads the new picture");
    QVERIFY(waitFor([&] { return guest.projectHost.docSource.blankColor == fill.name(); }));
    QTest::qWait(400);   // every echo has landed
    QCOMPARE(host.canvas->getOriginalImage().pixelColor(5, 5), fill);
    QCOMPARE(host.projectHost.docSource.blankColor, fill.name());
    QCOMPARE(guest.canvas->getOriginalImage().pixelColor(5, 5), fill);
    QJsonObject project;
    QJsonValue layout;
    QVERIFY(host.pairing->session()->store()->get(id, project, layout));
    QCOMPARE(project.value("blankColor").toString(), fill.name());
    host.pairing->leave();
  }

  // Following off stops only the leading: a stroke and a rename still reach the guest's open project.
  // On again, the guest is led to the host's project at once.
  void followingOffKeepsEditsAndOnAgainLeads() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    const QString a = pairUp(host, guest);
    QVERIFY(!a.isEmpty());
    host.pairing->setFollowing(false);
    host.canvas->commitLines({stencil::guitest::lineAt(20)});
    QVERIFY2(waitFor([&] { return guest.canvas->allLines().size() == 1; }), "a host's stroke reaches the guest");
    guest.canvas->commitLines({stencil::guitest::lineAt(20), stencil::guitest::lineAt(50)});
    QVERIFY2(waitFor([&] { return host.canvas->allLines().size() == 2; }), "a guest's stroke reaches the host");
    QCOMPARE(host.projectHost.activeProjectId, a);   // still its own project: its bin and saves name it (user report)
    host.projectHost.flows.renameProjectById(a, QStringLiteral("Renamed while off"));
    QVERIFY2(waitFor([&] { return guest.remote.session->getLink().name == QLatin1String("Renamed while off"); }), "and a rename");
    host.loadImageWithLayout(QImage::fromData(stencil::guitest::pngOf(Qt::black)), stencil::guitest::layoutOf({}));
    host.projectHost.createLocalProject(QStringLiteral("second %1").arg(QDateTime::currentMSecsSinceEpoch()), false);
    const QString b = host.projectHost.activeProjectId;
    QTest::qWait(400);
    QCOMPARE(guest.remote.session->getLink().id, a);   // not led while off
    host.pairing->setFollowing(true);
    QVERIFY2(waitFor([&] { return guest.remote.session->getLink().id == b; }), "on again: led to the host's project");
    host.pairing->leave();
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.pairSync.gui.moc"
