// MainWindow GUI e2e — a sharing host's assistant status as its guest shows it (contracts/pair §6c): the
// host turning its assistant off while it shares tells the guest at once, and turning it back on says
// connected again. Loopback only.
#include "../../MainWindow.gui.hpp"
#include "../../../src/app/pair/PairController.hpp"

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

  // `host` shares a 200×150 blank; `guest` joins as a viewer and follows it.
  static bool pairUp(MainWindow& host, MainWindow& guest) {
    PairFollow::writeOn(true);
    host.show();
    guest.show();
    host.parts.sourceOpener.createBlankImage(QColor("#ffffff"), 200, 150);
    bool hosted = false, joined = false;
    host.pairing->host({}, [&hosted](bool ok, QString) { hosted = ok; });
    if (!waitFor([&hosted] { return hosted; })) return false;
    const auto [hostEnd, guestEnd] = pair::loopbackPair(nullptr);
    pair::PairHost::LinkOptions opts;
    opts.access = [] { return QStringLiteral("view"); };
    opts.secret = QStringLiteral("status-secret");
    host.pairing->addGuestLink(hostEnd, opts);
    guest.pairing->join(guestEnd, opts.secret, [&joined](bool ok, QString) { joined = ok; });
    return waitFor([&joined] { return joined; }) && waitFor([&guest] { return guest.canvas->hasImage(); });
  }

  static std::optional<bool> guestSees(MainWindow& guest) {
    return guest.chatSession->sharedAssistant ? guest.chatSession->sharedAssistant->ok : std::nullopt;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void theHostTurningItsAssistantOffTellsTheGuest() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    for (MainWindow* w : {&host, &guest}) w->resize(1100, 760);
    QVERIFY(pairUp(host, guest));
    for (MainWindow* w : {&host, &guest}) {
      w->findChild<QAction*>("actChat")->setChecked(true);
      QTRY_VERIFY(w->chatDock->isVisible());
    }
    host.settings.llmProvider = "ollama";
    host.settings.llmBaseUrl = "http://localhost:11434";
    MockChatTransport mock;
    host.parts.chatAppliers.llmClient = std::make_unique<stencil::llm::LlmClient>(&mock);
    host.pairing->setChatShare(true);
    QTRY_VERIFY_WITH_TIMEOUT(guestSees(guest) == true, 8000);

    Settings off = host.settings;
    off.llmProvider = QStringLiteral("none");
    host.applySettings(off, /*persist=*/false);
    QTRY_VERIFY2_WITH_TIMEOUT(guestSees(guest) == false, "switched off, it says so at once", 8000);

    Settings on = host.settings;
    on.llmProvider = QStringLiteral("ollama");
    host.applySettings(on, /*persist=*/false);
    QTRY_VERIFY_WITH_TIMEOUT(guestSees(guest) == true, 8000);
    host.pairing->leave();
    QTRY_VERIFY(guest.pairing->state().status != QLatin1String("joined"));
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.chatShareStatus.gui.moc"
