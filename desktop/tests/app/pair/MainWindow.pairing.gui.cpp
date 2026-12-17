// MainWindow GUI e2e — a window hosting its open project over a pairing: the editor relinked through
// its own responder, the pair address kept out of Open In, share links, a copy and the assistant
// (contracts/pair §7), and the shared project saved back locally when the pairing ends or the window
// closes, after a guest's edit had moved the editor off it; and the Pairing window's invite cards
// sliding in and out under its height ease, and two of them fitting whole in every skin. Loopback only.
#include "../../MainWindow.gui.hpp"
#include "PairDialog.hpp"
#include "ConnectDialog.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"

#include <QScrollBar>
#include "../remote/coEditGui.hpp"
#include "../../../src/app/pair/PairController.hpp"
#include "../../../src/app/meta/SharedState.hpp"
#include "../../../src/app/project/copy/ProjectCopy.hpp"
#include "../../../src/support/share/shareRows.hpp"

using stencil::net::ServerClient;
using namespace stencil::gui;
namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // A shown window holding a picture saved as a local project, hosted over a pairing.
  static QString hostOpenProject(MainWindow& win) {
    win.loadImageWithLayout(QImage::fromData(stencil::guitest::pngOf(Qt::white)), stencil::guitest::layoutOf({}));
    win.projectHost.createLocalProject(QStringLiteral("paired %1").arg(QDateTime::currentMSecsSinceEpoch()), false);
    const QString id = win.projectHost.activeProjectId;
    bool hosted = false;
    win.pairing->host({}, [&hosted](bool ok, QString) { hosted = ok; });
    QElapsedTimer t;
    t.start();
    while (!hosted && t.elapsed() < 5000) QTest::qWait(20);
    return hosted ? id : QString();
  }

  static const Project* stored(const QString& id) {
    for (const Project& p : SharedState::instance().getProjects())
      if (QString::fromStdString(p.meta.id) == id) return &p;
    return nullptr;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // A card arrives and leaves on the row motion (user report: no animation played): its slot slides
  // open while the window eases, New invite under it never clipped by the page, and a cancelled card
  // slides shut before it goes. The window only ever moves one way, so the two never fight.
  void anInviteCardSlidesInAndOut() {
    const auto motion = withMotion();
    PairDialog::Hooks h;
    h.state = [] { return PairDialog::State{QStringLiteral("host"), QStringLiteral("hosting"), {}, {}, {}, true, false}; };
    int made = 0;
    h.invite = [&made](PairDialog::Made done) { ++made; done(true, made, QStringLiteral("STENCIL-OFFER-1:gui%1").arg(made)); };
    h.cancelInvite = [](int) {};
    PairDialog dlg(h, {{QStringLiteral("p1"), QStringLiteral("alpha"), true}});
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    auto* invite = dlg.findChild<QPushButton*>(QStringLiteral("pairInvite"));
    auto* tabs = dlg.findChild<QTabWidget*>(QStringLiteral("pairTabs"));
    const auto lastSlot = [&dlg] { return dlg.findChildren<QFrame*>(QStringLiteral("pairInviteCard")).last()->parentWidget(); };
    // Samples the window over ~600 ms: its heights, whether `row` was caught mid-slide, and New invite clipped.
    const auto watch = [&](QWidget* row, QList<int>& heights, bool& slid, bool& clipped) {
      heights = {dlg.height()};
      for (int i = 0; i < 20; ++i) {
        settle([] { return false; }, 30);
        if (dlg.height() != heights.last()) heights << dlg.height();
        slid = slid || (row && row->maximumHeight() > 0 && row->maximumHeight() < QWIDGETSIZE_MAX);
        clipped = clipped || invite->mapTo(tabs, QPoint(0, invite->height())).y() > tabs->height();
      }
    };
    invite->click();
    QPointer<QWidget> slot = lastSlot();
    // A first card arrives with the cards' row, which slides open in the hint's place.
    QWidget* cardsRow = dlg.findChild<QScrollArea*>(QStringLiteral("pairInviteScroll"))->parentWidget();
    QList<int> in, out;
    bool slidIn = false, slidOut = false, clipped = false;
    watch(cardsRow, in, slidIn, clipped);
    QVERIFY2(slidIn, "a card slides its height open");
    // …then gathers out of its cloud, as Open Image's preview does (user report: it only appeared).
    QVERIFY2(QTest::qWaitFor([&dlg] {
               const auto clouds = dlg.findChildren<QWidget*>(QString::fromLatin1(DisintegrateOverlay::OBJECT_NAME));
               const int card = dlg.findChildren<QFrame*>(QStringLiteral("pairInviteCard")).last()->height();
               return std::any_of(clouds.cbegin(), clouds.cend(), [card](QWidget* fx) { return fx->height() > card; });
             }, 1500), "the card gathers out of its own cloud");
    QVERIFY2(in.size() >= 4 && std::is_sorted(in.cbegin(), in.cend()), qPrintable(QStringLiteral("the window grew in one ease: %1").arg(in.size())));
    QCOMPARE(slot->maximumHeight(), QWIDGETSIZE_MAX);
    settle([] { return false; }, 700);   // the card's gather and the window's last refit land first
    slot->findChild<QPushButton*>(QStringLiteral("pairCancelInvite"))->click();
    // The last card leaves with the cards' row, the hint forming in its place.
    QVERIFY2(cardsRow->isVisible(), "a cancelled card is still on show while it leaves");
    watch(cardsRow, out, slidOut, clipped);
    QVERIFY2(slidOut, "a cancelled card slides shut");
    // A pixel or two of settling while the slot is held aside, the shrink is one ease.
    QString seen; for (int hh : out) seen += QString::number(hh) + " ";
    const auto peak = std::max_element(out.cbegin(), out.cend());
    QVERIFY2(out.size() >= 4 && *peak - out.first() <= 3 && std::is_sorted(std::make_reverse_iterator(out.cend()), std::make_reverse_iterator(peak)),
             qPrintable("the window shrank in one ease: " + seen));
    QVERIFY2(!clipped, "the page follows the sliding card: New invite is never cut off");
    QTRY_VERIFY2(slot.isNull(), "the card is deleted once it has left");
    QTRY_COMPARE(dlg.height(), stencil::support::naturalHeight(&dlg));   // the hint lands after the card has gone
  }

  // A card is under the list's cap, so it shows whole: no scrollbar and no cut border, in each base skin
  // and with its answer focused (user report: Webcore measured it before its font reached it).
  void anInviteCardFitsWithoutAScrollbar() {
    MainWindow win(nullptr, false);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    const auto wear = [](support::Skin skin) {
      support::applyAquaLook(false);
      support::applyWebcoreLook(false);
      support::setSkin(skin);
      if (skin == support::Skin::AQUA) support::applyAquaLook(true);
      if (skin == support::Skin::WEBCORE) support::applyWebcoreLook(true);
    };
    const auto restore = qScopeGuard([&wear] { wear(support::Skin::DEFAULT); });
    for (const support::Skin skin : {support::Skin::DEFAULT, support::Skin::AQUA, support::Skin::WEBCORE}) {
      wear(skin);
      PairDialog::Hooks h;
      h.state = [] { return PairDialog::State{QStringLiteral("host"), QStringLiteral("hosting"), {}, {}, {}, true, false}; };
      int made = 0;
      h.invite = [&made](PairDialog::Made done) { ++made; done(true, made, QStringLiteral("STENCIL-OFFER-1:fit%1").arg(made)); };
      PairDialog dlg(h, {});
      dlg.findChild<QPushButton*>(QStringLiteral("pairInvite"))->click();
      dlg.show();
      QVERIFY(QTest::qWaitForWindowExposed(&dlg));
      auto* scroll = dlg.findChild<QScrollArea*>(QStringLiteral("pairInviteScroll"));
      for (QLineEdit* answer : dlg.findChildren<QLineEdit*>(QStringLiteral("pairAnswerIn"))) {
        answer->setFocus();
        settle([] { return false; }, 150);
        QVERIFY2(scroll->verticalScrollBar()->maximum() == 0 && !scroll->verticalScrollBar()->isVisible(),
                 qPrintable(QStringLiteral("skin %1: the list scrolls by %2px").arg(int(skin)).arg(scroll->verticalScrollBar()->maximum())));
      }
      dlg.reject();
    }
  }

  void thePairAddressStaysInThePairing() {
    MainWindow win(nullptr, false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    const QString id = hostOpenProject(win);
    QVERIFY(!id.isEmpty());
    const RemoteLink& link = win.remote.session->getLink();
    QVERIFY(ServerClient::isPairAddress(link.address));
    QCOMPARE(link.id, id);

    const ProjectFlows::OpenInSource src = win.projectHost.flows.liveOpenInSource();
    QVERIFY2(src.serverUrl.isEmpty() && src.serverId.isEmpty(), "Open In names no pair address");
    QVERIFY2(!src.image.isNull() && !src.layout.isEmpty(), "Open In hands a paired project on as a local one");
    {
      // A pairing has its own window: the Servers list never shows its pair address.
      ConnectDialog servers(win.ensureConnections());
      const QList<QLabel*> labels = servers.findChildren<QLabel*>();
      QVERIFY2(std::none_of(labels.cbegin(), labels.cend(), [](QLabel* l) { return l->text().contains(QLatin1String("pair.invalid")); }),
               "the Servers window lists no pairing");
    }

    const auto texts = support::projectShareTexts(QStringLiteral("Shared"), QString(), link.address, link.id);
    QVERIFY2(!texts.contains(support::ShareItem::LINK_SERVER), "no share link names the pair address");
    QVERIFY(texts.contains(support::ShareItem::LINK_NAME));
    for (const QString& t : texts) QVERIFY(!t.contains(QLatin1String(".pair.invalid")));

    win.settings.llmProvider = QStringLiteral("stencil-server");
    win.settings.llmServerUrl.clear();
    QVERIFY2(!ServerClient::isPairAddress(win.parts.chatAppliers.currentLlmSettings().serverUrl),
             "the assistant never defaults to the pairing");

    QString copied;
    bool copiedOk = false;
    win.projectHost.copy.run(CopyRequest{}, [&](bool ok, QString newId, QString) { copiedOk = ok; copied = newId; });
    QTRY_VERIFY(copiedOk);
    QVERIFY2(stored(copied), "a copy of a paired project is made on this computer");
    win.pairing->leave();
  }

  void endingThePairingSavesTheSharedProjectLocally() {
    MainWindow win(nullptr, false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    const QString id = hostOpenProject(win);
    QVERIFY(!id.isEmpty());
    win.canvas->commitLines({stencil::guitest::lineAt(20), stencil::guitest::lineAt(40)});
    win.projectHost.activeProjectId.clear();   // what a guest's edit, reloaded, leaves behind
    win.pairing->leave();
    QTRY_COMPARE(win.pairing->state().status, QStringLiteral("ended"));
    QCOMPARE(win.projectHost.activeProjectId, id);
    QVERIFY(win.remote.session->getLink().address.isEmpty());
    QVERIFY(stored(id) && stored(id)->lines.size() == 2);
  }

  void closingWhileHostingSavesTheSharedProjectLocally() {
    QPointer<MainWindow> win = stencil::guitest::newShownWindow();
    QVERIFY(QTest::qWaitForWindowExposed(win));
    const QString id = hostOpenProject(*win);
    QVERIFY(!id.isEmpty());
    win->settings.syncToServer = false;   // no push carries the edit: the close itself must keep it
    win->canvas->commitLines({stencil::guitest::lineAt(30)});
    win->projectHost.activeProjectId.clear();
    win->close();
    QTRY_VERIFY(win.isNull());
    QVERIFY2(stored(id) && stored(id)->lines.size() == 1, "a window closed while hosting keeps the shared project's edits");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.pairing.gui.moc"
