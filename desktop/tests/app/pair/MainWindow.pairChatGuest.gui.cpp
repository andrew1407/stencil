// MainWindow GUI e2e — what an editor guest's message may make the host's assistant do (contracts/pair
// §6c): a plan with variants is refused whole, as variants render result files beside the host's picture;
// its turn raises no question on the host's dock nor answers the host's open one; and a guest's turn is its
// own: no Retry for the host, judged as its answer lands, stopped as its guest leaves. Loopback only.
#include "../../MainWindow.gui.hpp"
#include "../../../src/app/pair/PairController.hpp"

#include <QPushButton>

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

  // `host` shares a 200×150 blank; `guest` joins as an editor and follows it.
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
    opts.access = [] { return QStringLiteral("edit"); };
    opts.secret = QStringLiteral("chat-guest-secret");
    host.pairing->addGuestLink(hostEnd, opts);
    guest.pairing->join(guestEnd, opts.secret, [&joined](bool ok, QString) { joined = ok; });
    return waitFor([&joined] { return joined; }) && waitFor([&guest] { return guest.canvas->hasImage(); });
  }

  // Every card body the dock shows, one string.
  static QString transcript(MainWindow& w) {
    QStringList out;
    for (QLabel* l : w.chatDock->findChildren<QLabel*>())
      if (!l->property("chatBody").toString().isEmpty()) out << l->property("chatBody").toString();
    return out.join(QLatin1Char('|'));
  }

  static int askCards(MainWindow& w) {
    int n = 0;
    for (QLabel* l : w.chatDock->findChildren<QLabel*>()) n += l->text() == QLatin1String("Assistant asks");
    return n;
  }

  static QByteArray reply(const QString& planJson) {
    return QJsonDocument(QJsonObject{{"message", QJsonObject{{"content", planJson}}}}).toJson(QJsonDocument::Compact);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aGuestTurnRunsNoVariantsAndAsksNothing() {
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
    QTRY_VERIFY_WITH_TIMEOUT(guest.chatSession->sharedAssistant && guest.chatSession->sharedAssistant->ok.value_or(false), 8000);

    // The host's own question, left open.
    mock.response = reply(QStringLiteral(
        "{\"version\":1,\"reply\":\"Which?\",\"ask\":{\"question\":\"Which one?\",\"options\":[{\"label\":\"A\"},{\"label\":\"B\"}]}}"));
    host.chatSession->onChatSend("ask me");
    QTRY_COMPARE_WITH_TIMEOUT(askCards(host), 1, 8000);
    // A card's widgets show a turn after it is laid out (QLayout shows a new child from the event loop).
    const auto openSubmit = [&host]() -> QPushButton* {
      for (QPushButton* b : host.chatDock->findChildren<QPushButton*>())
        if (b->text() == QLatin1String("Submit") && b->property("accentCta").toBool() && !b->isHidden()) return b;
      return nullptr;
    };
    QTRY_VERIFY(openSubmit());
    QPushButton* submit = openSubmit();

    // Variants that only turn the picture: refused whole, the reason said.
    const QSize before = host.canvas->getImage().size();
    mock.response = reply(QStringLiteral(
        "{\"version\":1,\"reply\":\"A turned take.\",\"variants\":[{\"label\":\"turned\",\"actions\":[{\"op\":\"rotate\",\"dir\":\"left\"}]}]}"));
    guest.chatSession->onChatSend("show me a turned take");
    QTRY_VERIFY_WITH_TIMEOUT(transcript(guest).contains("can only edit the shared picture"), 8000);
    QCOMPARE(host.canvas->getImage().size(), before);

    // A guest's turn that asks: no card on the host's dock, the reply says why, the host's own card still open.
    mock.response = reply(QStringLiteral(
        "{\"version\":1,\"reply\":\"Pick one.\",\"ask\":{\"question\":\"Which way?\",\"options\":[{\"label\":\"Left\"},{\"label\":\"Right\"}]}}"));
    guest.chatSession->onChatSend("Left");
    QTRY_VERIFY_WITH_TIMEOUT(transcript(guest).contains("asks the host nothing"), 8000);
    QCOMPARE(askCards(host), 1);
    QVERIFY2(!submit->isHidden(), "a guest's message never answers the host's open question");
    QCOMPARE(host.canvas->getImage().size(), before);
    host.pairing->leave();
    QTRY_VERIFY(guest.pairing->state().status != QLatin1String("joined"));
  }

  // A guest's failed turn offers the host no Retry; a turn is judged as its answer lands; a guest leaving stops it.
  void aGuestTurnIsTheGuestsAlone() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    for (MainWindow* w : {&host, &guest}) w->resize(1100, 760);
    QVERIFY(pairUp(host, guest));
    for (MainWindow* w : {&host, &guest}) {
      w->findChild<QAction*>("actChat")->setChecked(true);
      QTRY_VERIFY(w->chatDock->isVisible());
    }
    host.settings.llmProvider = "ollama";
    host.settings.llmBaseUrl = "http://localhost:11434";
    DeferredChatTransport mock;
    host.parts.chatAppliers.llmClient = std::make_unique<stencil::llm::LlmClient>(&mock);
    host.pairing->setChatShare(true);
    QTRY_VERIFY_WITH_TIMEOUT(guest.chatSession->sharedAssistant && guest.chatSession->sharedAssistant->ok.value_or(false), 8000);
    const auto retries = [&host] {
      int n = 0;
      for (QPushButton* b : host.chatDock->findChildren<QPushButton*>()) n += b->text() == QLatin1String("Retry");
      return n;
    };

    mock.status = 500;
    mock.response = QByteArrayLiteral("{\"error\":\"down\"}");
    guest.chatSession->onChatSend("turn it");
    QTRY_VERIFY_WITH_TIMEOUT(!mock.parked.isEmpty(), 8000);
    mock.answerNext();
    QTRY_VERIFY_WITH_TIMEOUT(!host.chatSession->turnBusy(), 8000);
    QCOMPARE(retries(), 0);   // a guest's message is never re-run as the host's own

    // Made a viewer while its answer is out: judged as it lands, nothing changes.
    mock.status = 200;
    mock.response = reply(QStringLiteral("{\"version\":1,\"reply\":\"Turned.\",\"actions\":[{\"op\":\"rotate\",\"dir\":\"left\"}]}"));
    const QSize before = host.canvas->getImage().size();
    guest.chatSession->onChatSend("turn it now");
    QTRY_VERIFY_WITH_TIMEOUT(!mock.parked.isEmpty(), 8000);
    const QList<pair::PairHost::GuestView> peers = host.pairing->session()->peers();
    QCOMPARE(peers.size(), 1);
    QVERIFY(host.pairing->setGuestAccess(peers.first().id, QStringLiteral("view")));
    mock.answerNext();
    QTRY_VERIFY_WITH_TIMEOUT(transcript(host).contains("joined as a viewer"), 8000);
    QCOMPARE(host.canvas->getImage().size(), before);

    // A guest leaving while its turn runs stops it.
    QVERIFY(host.pairing->setGuestAccess(peers.first().id, QStringLiteral("edit")));
    guest.chatSession->onChatSend("once more");
    QTRY_VERIFY_WITH_TIMEOUT(!mock.parked.isEmpty() && host.chatSession->turnBusy(), 8000);
    guest.pairing->leave();
    QTRY_VERIFY_WITH_TIMEOUT(host.pairing->session()->peers().isEmpty(), 8000);
    mock.answerNext();   // the parked answer lands as the stopped turn it now is
    QTRY_VERIFY_WITH_TIMEOUT(!host.chatSession->turnBusy(), 8000);
    QVERIFY2(transcript(host).contains("Stopped") && !transcript(host).contains("left the pairing"), qPrintable(transcript(host)));
    QCOMPARE(host.canvas->getImage().size(), before);
    host.pairing->leave();
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.pairChatGuest.gui.moc"
