// MainWindow GUI e2e — what a guest keeps when its pairing ends (contracts/pair §7): the host's
// work it showed clears and unlinks, whether the host leaves or removes it, while the host keeps its
// project; the guest's own project saved to the host stays open and unlinked,
// and its local copy of a host project stays. One project the host deletes or stops sharing leaves
// the same way while the pairing goes on, following off; and an open Projects window lists the
// guest's own project again. Loopback only.
#include "../../MainWindow.gui.hpp"
#include "ProjectsDialog.hpp"

#include "../remote/coEditGui.hpp"
#include "../../../src/app/pair/PairController.hpp"
#include "ProjectTransferController.hpp"
#include "SharedState.hpp"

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

  // `host` shares its open local project (a white picture); `guest` joins and follows it.
  static QString pairUp(MainWindow& host, MainWindow& guest) {
    PairFollow::writeOn(true);
    host.show();
    guest.show();
    host.loadImageWithLayout(QImage::fromData(stencil::guitest::pngOf(Qt::white)), stencil::guitest::layoutOf({}));
    host.projectHost.createLocalProject(QStringLiteral("shared %1").arg(QDateTime::currentMSecsSinceEpoch()), false);
    const QString id = host.projectHost.activeProjectId;
    bool hosted = false, joined = false;
    host.pairing->host({}, [&hosted](bool ok, QString) { hosted = ok; });
    if (!waitFor([&hosted] { return hosted; })) return QString();
    const auto [hostEnd, guestEnd] = pair::loopbackPair(nullptr);
    pair::PairHost::LinkOptions opts;
    opts.access = [] { return QStringLiteral("edit"); };   // an editor guest, as an edit invite makes it
    opts.secret = QStringLiteral("end-secret");
    host.pairing->addGuestLink(hostEnd, opts);
    guest.pairing->join(guestEnd, opts.secret, [&joined](bool ok, QString) { joined = ok; });
    if (!waitFor([&joined] { return joined; })) return QString();
    return waitFor([&] { return guest.remote.session->getLink().id == id && guest.canvas->hasImage(); }) ? id : QString();
  }

  static bool stored(const QString& id) {
    for (const Project& p : SharedState::instance().getProjects())
      if (p.meta.id == id.toStdString()) return true;
    return false;
  }

  static const Project* named(MainWindow& w, const QString& name) {
    for (const Project& p : w.projectHost.projectList)
      if (p.meta.name == name.toStdString()) return &p;
    return nullptr;
  }

  static bool toastSays(MainWindow& w, const QString& words) {
    const QLabel* t = w.notify->toasts()->lastToast();
    return t && t->text().contains(words);
  }

  static bool ended(MainWindow& w) { return w.pairing->state().status == QLatin1String("ended"); }

  static QListWidgetItem* rowOf(ProjectsDialog& dlg, const QString& id, const QString& server) {
    auto* list = dlg.findChild<QListWidget*>(QStringLiteral("projectsList"));
    for (int i = 0; list && i < list->count(); ++i)
      if (list->item(i)->data(Qt::UserRole).toString() == id && list->item(i)->data(Qt::UserRole + 1).toString() == server)
        return list->item(i);
    return nullptr;
  }

  // The guest's editor is empty and unlinked, no local project left in its place; the host keeps its project.
  static void verifyDropped(MainWindow& host, MainWindow& guest, const QString& id, qsizetype guestProjects) {
    QVERIFY(waitFor([&] { return ended(guest); }));
    QVERIFY2(!guest.canvas->hasImage() && guest.projectHost.activeProjectId.isEmpty(), "the host's work leaves the editor");
    QVERIFY2(guest.remote.session->getLink().address.isEmpty(), "the editor's pair link is gone");
    QVERIFY2(qsizetype(guest.projectHost.projectList.size()) == guestProjects, "following made no local project");
    QVERIFY2(host.projectHost.findProject(id.toStdString()) && host.canvas->hasImage(), "the host keeps its project");
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void theHostLeavingDropsTheHostsWork() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    const QString id = pairUp(host, guest);
    QVERIFY(!id.isEmpty());
    const qsizetype before = qsizetype(guest.projectHost.projectList.size());
    host.pairing->leave();
    verifyDropped(host, guest, id, before);
  }

  void aRemovedGuestDropsTheHostsWork() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    const QString id = pairUp(host, guest);
    QVERIFY(!id.isEmpty());
    const qsizetype before = qsizetype(guest.projectHost.projectList.size());
    int guestId = 0;
    for (const pair::PairHost::GuestView& g : host.pairing->state().peers)
      if (!g.own) guestId = g.id;
    QVERIFY(host.pairing->removeGuest(guestId));
    verifyDropped(host, guest, id, before);
    QVERIFY2(host.pairing->isActive(), "the host goes on hosting");
    host.pairing->leave();
  }

  void theGuestsOwnWorkStaysLocal() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    const QString id = pairUp(host, guest);
    QVERIFY(!id.isEmpty());
    const QString address = guest.pairing->state().address;
    const QString copyName = QStringLiteral("copy %1").arg(QDateTime::currentMSecsSinceEpoch());
    guest.projectTransfer->makeLocalCopyOfServerProject(address, id, copyName);
    QVERIFY(waitFor([&] { return named(guest, copyName) && guest.remote.session->getLink().address.isEmpty(); }));
    guest.projectHost.flows.resetToBlankEditor();
    guest.loadImageWithLayout(QImage::fromData(stencil::guitest::pngOf(Qt::gray)), stencil::guitest::layoutOf({}));
    guest.projectHost.createLocalProject(QStringLiteral("mine %1").arg(QDateTime::currentMSecsSinceEpoch()), false);
    const QString mine = guest.projectHost.activeProjectId;
    guest.projectTransfer->moveLocalProjectToServer(address, mine, /*keepLocal=*/true);
    QVERIFY(waitFor([&] {
      const QString onHost = guest.pairing->links.all().value(mine);
      return !onHost.isEmpty() && guest.remote.session->getLink().id == onHost;
    }));
    const QString onHost = guest.pairing->links.all().value(mine);
    QCOMPARE(guest.pairing->links.find(onHost), mine);   // a Save to host notes the guest's own project
    host.pairing->leave();
    QVERIFY(waitFor([&] { return ended(guest); }));
    QVERIFY2(guest.pairing->links.find(onHost).isEmpty(), "the links are cleared");
    QCOMPARE(guest.projectHost.activeProjectId, mine);
    QVERIFY2(guest.canvas->hasImage(), "the guest's own project stays open");
    QVERIFY2(guest.remote.session->getLink().address.isEmpty(), "and unlinked");
    QVERIFY2(guest.projectHost.findProject(mine.toStdString()) && stored(mine), "its own project stays stored");
    QVERIFY2(named(guest, copyName), "a local copy of a host project stays");
  }

  // The Projects window open across the pairing's end: the own project its host row stood for is listed again.
  void anOpenProjectsWindowListsTheOwnProjectAgain() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    const QString id = pairUp(host, guest);
    QVERIFY(!id.isEmpty());
    const QString address = guest.pairing->state().address;
    guest.projectHost.flows.resetToBlankEditor();
    guest.loadImageWithLayout(QImage::fromData(stencil::guitest::pngOf(Qt::gray)), stencil::guitest::layoutOf({}));
    guest.projectHost.createLocalProject(QStringLiteral("mine %1").arg(QDateTime::currentMSecsSinceEpoch()), false);
    const QString mine = guest.projectHost.activeProjectId;
    guest.projectTransfer->moveLocalProjectToServer(address, mine, /*keepLocal=*/true);
    QVERIFY(waitFor([&] { return guest.pairing->links.all().contains(mine); }));
    ProjectsDialog dlg(guest.projectHost.projectList, QDateTime::currentMSecsSinceEpoch(), guest.remote.conns());
    guest.projectHost.flows.wireProjectsRequests(dlg, [] { return false; });
    dlg.show();
    QVERIFY2(waitFor([&] { return rowOf(dlg, id, address) != nullptr; }), "the host's rows are listed");
    QVERIFY2(!rowOf(dlg, mine, QString()), "while paired the own project's host row stands for it");
    host.pairing->leave();
    QVERIFY(waitFor([&] { return ended(guest); }));
    QVERIFY2(waitFor([&] { return rowOf(dlg, mine, QString()) != nullptr; }), "its own row is back once the pairing ends");
    dlg.reject();
  }

  // A shared project the host deletes is unshared: a guest on it clears with a notice.
  void aProjectTheHostDeletesLeavesItsGuests() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    const QString id = pairUp(host, guest);
    QVERIFY(!id.isEmpty());
    host.pairing->setFollowing(false);   // the deleted event alone, no lead to an empty editor
    host.projectHost.flows.eraseLocalProject(id);
    QVERIFY2(!host.pairing->session()->store()->has(id), "deleting a shared project unshares it");
    QVERIFY(waitFor([&] { return guest.remote.session->getLink().address.isEmpty() && !guest.canvas->hasImage(); }));
    QVERIFY(toastSays(guest, QStringLiteral("The host stopped sharing this project")));
    QVERIFY2(guest.pairing->isActive() && host.pairing->isActive(), "the pairing goes on");
    host.pairing->leave();
    PairFollow::writeOn(true);
  }

  // The guest's own project the host stops sharing stays open, unlinked, its own.
  void anOwnProjectTheHostUnsharesStays() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    QVERIFY(!pairUp(host, guest).isEmpty());
    host.pairing->setFollowing(false);
    const QString address = guest.pairing->state().address;
    guest.projectHost.flows.resetToBlankEditor();
    guest.loadImageWithLayout(QImage::fromData(stencil::guitest::pngOf(Qt::gray)), stencil::guitest::layoutOf({}));
    guest.projectHost.createLocalProject(QStringLiteral("mine %1").arg(QDateTime::currentMSecsSinceEpoch()), false);
    const QString mine = guest.projectHost.activeProjectId;
    guest.projectTransfer->moveLocalProjectToServer(address, mine, /*keepLocal=*/true);
    QString onHost;
    QVERIFY(waitFor([&] { onHost = guest.pairing->links.all().value(mine); return !onHost.isEmpty() && guest.remote.session->getLink().id == onHost; }));
    host.pairing->unshare(onHost);
    QVERIFY(waitFor([&] { return guest.remote.session->getLink().address.isEmpty(); }));
    QCOMPARE(guest.projectHost.activeProjectId, mine);
    QVERIFY2(guest.canvas->hasImage() && guest.projectHost.findProject(mine.toStdString()), "it stays open, a local project");
    QVERIFY2(!guest.pairing->links.all().contains(mine), "unlinked");
    QVERIFY(toastSays(guest, QStringLiteral("it stays here as your own")));
    host.pairing->leave();
    PairFollow::writeOn(true);
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.pairEnd.gui.moc"
