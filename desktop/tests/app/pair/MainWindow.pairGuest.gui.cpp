// MainWindow GUI e2e — two windows paired over a loopback link (contracts/pair §6a): the guest follows
// the host's project, cannot replace its picture (anything loaded over it starts a local project) or remove it, and
// sees the host by name in pickers and Projects rows; a guest's paste to the host starts a project
// there, a move to local copies, and the host's paste replaces its shared picture in place.
#include "../../MainWindow.gui.hpp"
#include "ProjectsDialog.hpp"

#include <QClipboard>
#include <QListWidget>
#include <QMenu>
#include <QTemporaryDir>
#include "../remote/coEditGui.hpp"
#include "../../../src/app/pair/PairController.hpp"
#include "../../../src/app/pair/PairTarget.hpp"
#include "ProjectTransferController.hpp"

using stencil::net::ServerClient;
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

  // `host` shares its open local project; `guest` joins it over a loopback link.
  static QString pairUp(MainWindow& host, MainWindow& guest) {
    PairFollow::writeOn(true);
    host.loadImageWithLayout(QImage::fromData(stencil::guitest::pngOf(Qt::white)), stencil::guitest::layoutOf({}));
    host.projectHost.createLocalProject(QStringLiteral("shared %1").arg(QDateTime::currentMSecsSinceEpoch()), false);
    const QString id = host.projectHost.activeProjectId;
    bool hosted = false, joined = false;
    host.pairing->host({}, [&hosted](bool ok, QString) { hosted = ok; });
    if (!waitFor([&hosted] { return hosted; })) return QString();
    const auto [hostEnd, guestEnd] = pair::loopbackPair(nullptr);
    pair::PairHost::LinkOptions opts;
    opts.access = [] { return QStringLiteral("edit"); };   // an editor guest, as an edit invite makes it
    opts.secret = QStringLiteral("gui-secret");
    host.pairing->addGuestLink(hostEnd, opts);
    guest.pairing->join(guestEnd, opts.secret, [&joined](bool ok, QString) { joined = ok; });
    return waitFor([&joined] { return joined; }) ? id : QString();
  }

  // The row menu's labels, read while it is up, then closed.
  static QStringList menuTexts(ProjectsDialog& dlg, QListWidgetItem* row) {
    QStringList texts;
    QTimer::singleShot(0, [&texts] {
      QMenu* menu = nullptr;
      for (int i = 0; i < 200 && !menu; ++i) {
        menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
        if (!menu) QTest::qWait(10);
      }
      if (!menu) return;
      for (QAction* a : menu->actions()) texts << QString(a->text()).remove('&');
      menu->close();
    });
    auto* list = dlg.findChild<QListWidget*>(QStringLiteral("projectsList"));
    emit list->customContextMenuRequested(list->visualItemRect(row).center());
    return texts;
  }

  static QString originalHash(MainWindow& host, const QString& id) {
    QJsonObject project;
    QJsonValue layout;
    host.pairing->session()->store()->get(id, project, layout);
    return project.value("originalHash").toString();
  }

  static QListWidgetItem* rowOf(ProjectsDialog& dlg, const QString& id, const QString& server) {
    auto* list = dlg.findChild<QListWidget*>(QStringLiteral("projectsList"));
    for (int i = 0; list && i < list->count(); ++i)
      if (list->item(i)->data(Qt::UserRole).toString() == id && list->item(i)->data(Qt::UserRole + 1).toString() == server)
        return list->item(i);
    return nullptr;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void theGuestFollowsAndCannotReplaceTheHostsPicture() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    host.show();
    guest.show();
    const QString id = pairUp(host, guest);
    QVERIFY(!id.isEmpty());
    const QString address = guest.pairing->state().address;
    QVERIFY2(waitFor([&] { return guest.remote.session->getLink().id == id && guest.canvas->hasImage(); }),
             "the guest's empty editor opens the host's project from the welcome's focus");
    QCOMPARE(guest.remote.session->getLink().address, address);
    QVERIFY2(!guest.parts.sourceOpener.canReplaceActive(), "Replace image is off over the host's project");
    QVERIFY2(host.parts.sourceOpener.canReplaceActive(), "the host still replaces its own");
    guest.refreshActions();
    host.refreshActions();
    QVERIFY2(guest.acts.clearProject->isVisible() && !guest.acts.clearProject->isEnabled(), "the guest's bin shows, greyed");
    QCOMPARE(guest.acts.clearProject->property(TIP_REASON_PROPERTY).toString(), QString(pairTarget::HOST_OWNS));
    QVERIFY2(host.acts.clearProject->isVisible() && host.acts.clearProject->isEnabled(), "the host's is live");
    QVERIFY(pairTarget::targetLabel(guest.pairing.get(), address).startsWith(QStringLiteral("Host · ")));
    QVERIFY2(pairTarget::targetUrls(guest.pairing.get(), guest.remote.conns()->urls()).contains(address),
             "a guest's picker offers its host");
    QVERIFY2(pairTarget::targetUrls(host.pairing.get(), host.remote.conns()->urls()).isEmpty(),
             "the host's own pair address is never a place to save to");
    host.pairing->leave();
  }

  void theProjectsMenusOfferTheHostsEntries() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    host.show();
    guest.show();
    const QString id = pairUp(host, guest);
    QVERIFY(!id.isEmpty());
    const QString address = guest.pairing->state().address;
    QVERIFY(waitFor([&] { return guest.remote.session->getLink().id == id; }));
    guest.loadImageWithLayout(QImage::fromData(stencil::guitest::pngOf(Qt::gray)), stencil::guitest::layoutOf({}));
    guest.projectHost.createLocalProject(QStringLiteral("mine"), false);
    const QString mine = guest.projectHost.activeProjectId;
    ProjectsDialog dlg(guest.projectHost.projectList, QDateTime::currentMSecsSinceEpoch(), guest.remote.conns());
    QVERIFY(pairTarget::joinedHost(guest.pairing.get()));
    dlg.setPair(pairTarget::projectsPair(guest.pairing.get()));
    dlg.show();
    QVERIFY(waitFor([&] { return rowOf(dlg, mine, QString()) && rowOf(dlg, id, address); }));
    const QStringList local = menuTexts(dlg, rowOf(dlg, mine, QString()));
    for (const char* item : {"Save to host", "Move to host", "Copy to host"})
      QVERIFY2(local.contains(QLatin1String(item)), item);
    QVERIFY2(!local.contains(QStringLiteral("Move to server")), "a pairing's address is never a server");
    const QStringList remote = menuTexts(dlg, rowOf(dlg, id, address));
    QVERIFY(remote.contains(QStringLiteral("Open from host")) && remote.contains(QStringLiteral("Make a local copy")));
    QVERIFY2(!remote.contains(QStringLiteral("Move to local")), "a host's project never moves off the host");
    rowOf(dlg, id, address)->setCheckState(Qt::Checked);
    auto* removeSel = [&] { for (auto* b : dlg.findChildren<QPushButton*>()) if (b->text() == "Remove selected") return b; return (QPushButton*)nullptr; }();
    QVERIFY2(removeSel && !removeSel->isEnabled(), "a ticked host project greys Remove selected, the host's to remove");
    dlg.reject();
    host.pairing->leave();
  }

  void aGuestsPasteToTheHostStartsAProjectThere() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    host.show();
    guest.show();
    const QString id = pairUp(host, guest);
    QVERIFY(!id.isEmpty());
    QVERIFY(waitFor([&] { return guest.remote.session->getLink().id == id; }));
    pair::PairHostStore* store = host.pairing->session()->store();
    const int before = int(store->ids().size());
    QImage img(90, 60, QImage::Format_RGB32);
    img.fill(Qt::red);
    QApplication::clipboard()->setImage(img);
    stencil::guitest::dismissModal(QStringLiteral("On the host"));
    guest.parts.sourceOpener.pasteImage();
    QVERIFY2(waitFor([&] { return int(store->ids().size()) == before + 1; }), "the paste becomes a new project on the host");
    QVERIFY2(waitFor([&] { return !guest.remote.session->getLink().id.isEmpty() && guest.remote.session->getLink().id != id; }),
             "the guest edits its new host project, never the host's open one");
    host.pairing->leave();
  }

  void theHostsPasteReplacesItsSharedPictureInPlace() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    host.show();
    guest.show();
    const QString id = pairUp(host, guest);
    QVERIFY(!id.isEmpty());
    pair::PairHostStore* store = host.pairing->session()->store();
    const auto hashOf = [&host, &id] { return originalHash(host, id); };
    const QString hash = hashOf();
    const auto locals = host.projectHost.projectList.size();
    QImage img(90, 60, QImage::Format_RGB32);
    img.fill(Qt::blue);
    QApplication::clipboard()->setImage(img);
    stencil::guitest::dismissModal(QStringLiteral("Replace"));
    host.parts.sourceOpener.pasteImage();
    QVERIFY2(waitFor([&] { return !hashOf().isEmpty() && hashOf() != hash; }), "the shared project's picture is replaced");
    QCOMPARE(host.remote.session->getLink().id, id);
    QCOMPARE(host.projectHost.projectList.size(), locals);
    QCOMPARE(store->ids().size(), qsizetype(1));
    host.pairing->leave();
  }

  // A plan's blank, a Replace and an open here over the host's project each start a local project.
  void loadsOverAHostsProjectStartLocalOnes() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    host.show();
    guest.show();
    const QString id = pairUp(host, guest);
    QVERIFY(!id.isEmpty());
    const QString address = guest.pairing->state().address, hash = originalHash(host, id);
    const auto onHost = [&] { return guest.remote.session->getLink().address == address && guest.canvas->hasImage(); };
    const auto onLocal = [&] { return guest.remote.session->getLink().address.isEmpty() && !guest.projectHost.activeProjectId.isEmpty(); };
    QVERIFY(waitFor(onHost));
    guest.parts.sourceOpener.createBlankImage(Qt::green, 100, 100);
    QVERIFY2(onLocal(), "a plan's blank leaves the host's project for a local one");
    QTemporaryDir dir;
    const QString png = dir.filePath(QStringLiteral("over.png"));
    QImage(80, 60, QImage::Format_RGB32).save(png);
    for (const bool replace : {false, true}) {
      guest.projectHost.flows.openServerProject(address, id);
      QVERIFY(waitFor(onHost));
      if (replace) guest.parts.sourceOpener.replaceProjectImage(png, false, true);
      else guest.parts.sourceOpener.openImageHere(png, false);
      QVERIFY2(waitFor(onLocal), replace ? "a Replace starts a local project" : "an open here starts a local project");
    }
    QTest::qWait(300);
    QCOMPARE(originalHash(host, id), hash);
    host.pairing->leave();
  }

  // A guest's Move to local (the batch's too) copies a host's project: only the host moves it.
  void aGuestsMoveToLocalCopiesTheHostsProject() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    host.show();
    guest.show();
    const QString id = pairUp(host, guest);
    QVERIFY(!id.isEmpty());
    QVERIFY(waitFor([&] { return guest.remote.session->getLink().id == id && guest.canvas->hasImage(); }));
    const auto locals = guest.projectHost.projectList.size();
    guest.projectTransfer->moveServerProjectToLocal(guest.pairing->state().address, id);
    QVERIFY2(waitFor([&] { return guest.projectHost.projectList.size() == locals + 1; }), "a local copy is made");
    QTest::qWait(200);
    QVERIFY2(guest.remote.session->getLink().id == id && host.pairing->session()->store()->has(id),
             "the guest still edits the host's project, which stays on the host");
    host.pairing->leave();
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.pairGuest.gui.moc"
