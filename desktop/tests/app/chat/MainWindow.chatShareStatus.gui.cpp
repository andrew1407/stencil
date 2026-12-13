// MainWindow GUI e2e — a sharing host's assistant status as its guest shows it (contracts/pair §6c): the
// host turning its assistant off while it shares tells the guest at once, and turning it back on says
// connected again. Loopback only.
#include "../../MainWindowPair.gui.hpp"
#include "../../../src/app/pair/PairController.hpp"

using namespace stencil::gui;
namespace pair = stencil::net::pair;

using stencil::guitest::PairPlan;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // `host` shares a 200×150 blank; `guest` joins as a viewer and follows it.
  static bool pairOver(MainWindow& host, MainWindow& guest, const stencil::guitest::PairPlan& plan, QString* sharedId = nullptr);
  static bool pairUp(MainWindow& host, MainWindow& guest) {
    return pairOver(host, guest, {"view", "status-secret", ""});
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

#include "../../MainWindowPairUp.gui.hpp"

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.chatShareStatus.gui.moc"
