// MainWindow GUI e2e — Projects to share ticked and unticked in the host's own Pairing window while a guest
// is in (contracts/pair §6a, §7): unticking the project the host shows takes it from the guest, whose editor
// clears, and keeps it the host's, open and unshared; ticking it again leads the guest back; a project the
// guest made on the host, unticked, stays the guest's own, its editor led back only while following. Loopback only.
#include "../../MainWindow.gui.hpp"

#include "../remote/coEditGui.hpp"
#include "../../../src/app/pair/PairController.hpp"
#include "ProjectTransferController.hpp"

#include "PairDialog.hpp"

#include <QListWidget>

using namespace stencil::gui;
namespace pair = stencil::net::pair;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static constexpr int WINDOW_UP_MS = 400;   // the Pairing window is up and polished
  static constexpr int REREAD_MS = 300;      // the controller's change has re-read the ticks

  static bool waitFor(const std::function<bool()>& ready, int ms = 5000) {
    QElapsedTimer t;
    t.start();
    while (!ready() && t.elapsed() < ms) QTest::qWait(20);
    return ready();
  }

  // The guest's toast says `words` within the wait: the last one shown, so a later one replaces it.
  static bool toastSays(MainWindow& w, const QString& words) {
    return waitFor([&] {
      const QLabel* t = w.notify->toasts()->lastToast();
      return t && t->text().contains(words);
    });
  }

  // `host` shares its open local project (a white picture); `guest` joins as an editor and follows it.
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
    opts.access = [] { return QStringLiteral("edit"); };
    opts.secret = QStringLiteral("untick-secret");
    host.pairing->addGuestLink(hostEnd, opts);
    guest.pairing->join(guestEnd, opts.secret, [&joined](bool ok, QString) { joined = ok; });
    if (!waitFor([&joined] { return joined; })) return QString();
    return waitFor([&] { return guest.remote.session->getLink().id == id && guest.canvas->hasImage(); }) ? id : QString();
  }

  // Opens the host's Pairing window and, inside it, ticks or unticks project `id`'s row; false when the
  // window lists no such row or the row did not keep the state it was given.
  static bool tickInWindow(MainWindow& host, const QString& id, bool on) {
    bool isKept = false;
    QTimer::singleShot(WINDOW_UP_MS, &host, [&] {
      auto* dlg = qobject_cast<PairDialog*>(QApplication::activeModalWidget());
      auto* list = dlg ? dlg->findChild<QListWidget*>(QStringLiteral("pairShareList")) : nullptr;
      for (int i = 0; list && i < list->count(); ++i) {
        QListWidgetItem* item = list->item(i);
        if (item->data(Qt::UserRole).toString() != id) continue;
        item->setCheckState(on ? Qt::Checked : Qt::Unchecked);
        QTest::qWait(REREAD_MS);
        isKept = list->isEnabled() && item->checkState() == (on ? Qt::Checked : Qt::Unchecked);
      }
      if (dlg) dlg->reject();
    });
    host.openPairDialog();
    return isKept;
  }

  // The guest's own project saved to the host, unticked there: unshared, and on the guest a local project
  // again, unlinked. Following, the guest is led back to what the host shows; not following, it stays on its own.
  static void untickGuestsOwn(bool isFollowing) {
    MainWindow host(nullptr, false), guest(nullptr, false);
    QVERIFY(!pairUp(host, guest).isEmpty());
    host.pairing->setFollowing(isFollowing);
    const QString address = guest.pairing->state().address;
    guest.projectHost.flows.resetToBlankEditor();
    guest.loadImageWithLayout(QImage::fromData(stencil::guitest::pngOf(Qt::gray)), stencil::guitest::layoutOf({}));
    guest.projectHost.createLocalProject(QStringLiteral("mine %1").arg(QDateTime::currentMSecsSinceEpoch()), false);
    const QString mine = guest.projectHost.activeProjectId;
    guest.projectTransfer->moveLocalProjectToServer(address, mine, /*keepLocal=*/true);
    QString onHost;
    QVERIFY(waitFor([&] { onHost = guest.pairing->links.all().value(mine); return !onHost.isEmpty() && host.pairing->session()->store()->has(onHost); }));
    QVERIFY2(tickInWindow(host, onHost, false), "the host's window lists the guest's project, and unticks it");
    QVERIFY2(!host.pairing->session()->store()->has(onHost), "unshared");
    QVERIFY2(toastSays(guest, QStringLiteral("it stays here as your own")), "the guest is told the project stays its own");
    QVERIFY2(guest.projectHost.findProject(mine.toStdString()) && !guest.pairing->links.all().contains(mine),
             "the guest keeps it, a local project unlinked from the host");
    if (isFollowing) {
      QVERIFY2(waitFor([&] { return guest.remote.session->getLink().id == host.projectHost.activeProjectId; }),
               "following, the guest is led back to the project the host shows");
    } else {
      QVERIFY2(guest.remote.session->getLink().address.isEmpty() && guest.projectHost.activeProjectId == mine && guest.canvas->hasImage(),
               "not following, it stays open on the guest as its own");
    }
    QVERIFY2(guest.pairing->isActive() && host.pairing->isActive(), "the pairing goes on");
    host.pairing->leave();
    PairFollow::writeOn(true);
  }

 private slots:
  void untickingTheShownProjectTakesItFromTheGuest() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    const QString id = pairUp(host, guest);
    QVERIFY(!id.isEmpty());
    QVERIFY2(tickInWindow(host, id, false), "the shown project's row unticks while hosting, and stays unticked");
    QVERIFY2(!host.pairing->session()->store()->has(id), "unticked: no longer shared");
    QVERIFY2(waitFor([&] { return guest.remote.session->getLink().address.isEmpty() && !guest.canvas->hasImage(); }),
             "the guest's editor, on it, clears");
    QVERIFY2(toastSays(guest, QStringLiteral("The host stopped sharing this project")), "…and the guest is told why");
    QVERIFY2(host.projectHost.activeProjectId == id && host.canvas->hasImage(), "the host keeps it open, its own");
    host.pairing->editorMoved();
    QTest::qWait(REREAD_MS);
    QVERIFY2(!host.pairing->session()->store()->has(id), "the host's editor still on it shares it no more");
    QVERIFY2(tickInWindow(host, id, true), "ticked again in the window");
    QVERIFY2(host.pairing->session()->store()->has(id), "shared again");
    QVERIFY2(waitFor([&] { return guest.remote.session->getLink().id == id && guest.canvas->hasImage(); }),
             "and the guest is led back to it");
    QVERIFY2(guest.pairing->isActive() && host.pairing->isActive(), "the pairing went on throughout");
    host.pairing->leave();
  }

  void aGuestsOwnProjectUntickedFollowingLeadsBack() { untickGuestsOwn(true); }
  void aGuestsOwnProjectUntickedNotFollowingStays() { untickGuestsOwn(false); }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.pairUntick.gui.moc"
