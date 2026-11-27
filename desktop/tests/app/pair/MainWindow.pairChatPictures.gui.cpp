// MainWindow GUI e2e — the shared chat's pictures between two paired windows (contracts/pair §6c): a guest's
// attached picture goes with its message, the host's assistant takes it as that turn's attachment while the
// host's own staged one stays staged, and it comes back on the guest's card; a host's result reaches the guest's
// card; a picture the host no longer holds shows its place empty; and the shared chat is stored nowhere — the
// host's own chat comes back when it stops. Browser twin: e2e/tests/browser/pair/pair-chat.spec.js. Loopback only.
#include "../../MainWindow.gui.hpp"
#include "../../../src/app/pair/PairController.hpp"

#include <QLabel>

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
    opts.secret = QStringLiteral("chat-pictures-secret");
    host.pairing->addGuestLink(hostEnd, opts);
    guest.pairing->join(guestEnd, opts.secret, [&joined](bool ok, QString) { joined = ok; });
    return waitFor([&joined] { return joined; }) && waitFor([&guest] { return guest.canvas->hasImage(); });
  }

  static QImage solid(int w, int h, QRgb c) {
    QImage img(w, h, QImage::Format_ARGB32);
    img.fill(c);
    return img;
  }

  // The sizes of every picture a request body carries in base64, wherever it sits.
  static void picturesIn(const QJsonValue& v, QList<QSize>& out) {
    if (v.isObject()) for (const QJsonValue& c : v.toObject()) picturesIn(c, out);
    if (v.isArray()) for (const QJsonValue& c : v.toArray()) picturesIn(c, out);
    if (v.isString() && v.toString().size() > 40) {
      const QImage img = QImage::fromData(QByteArray::fromBase64(v.toString().toLatin1()));
      if (!img.isNull()) out << img.size();
    }
  }

  // The places on the dock's cards: those filled with a picture, and those left empty with the reason.
  static int filled(MainWindow& w) {
    int n = 0;
    for (QLabel* l : w.chatDock->findChildren<QLabel*>()) n += l->property("chatPicture").toBool() && !l->pixmap().isNull();
    return n;
  }
  static QStringList gone(MainWindow& w) {
    QStringList out;
    for (QLabel* l : w.chatDock->findChildren<QLabel*>()) if (l->property("chatPictureGone").toBool()) out << l->text();
    return out;
  }

  static QStringList bodies(MainWindow& w) {
    QStringList out;
    for (QLabel* l : w.chatDock->findChildren<QLabel*>())
      if (!l->property("chatBody").toString().isEmpty()) out << l->property("chatBody").toString();
    return out;
  }

  static QByteArray reply(const QString& planJson) {
    return QJsonDocument(QJsonObject{{"message", QJsonObject{{"content", planJson}}}}).toJson(QJsonDocument::Compact);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void picturesCrossTheSharedChat() {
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
    mock.response = reply(QStringLiteral("{\"version\":1,\"reply\":\"Noted.\",\"actions\":[]}"));
    host.chatSession->onChatSend("mine before sharing");
    QTRY_COMPARE(bodies(host).size(), 2);

    host.pairing->setChatShare(true);
    QTRY_VERIFY_WITH_TIMEOUT(guest.chatSession->sharedAssistant && guest.chatSession->sharedAssistant->ok.value_or(false), 8000);
    host.chatDock->addAttachmentImage(solid(11, 7, 0xff00ff00), QStringLiteral("host.png"));

    // The guest's picture goes with its words, its composer cleared as a send clears it.
    mock.response = reply(QStringLiteral("{\"version\":1,\"reply\":\"A red one.\",\"actions\":[]}"));
    const int asked = int(mock.allBodies.size());
    guest.chatDock->addAttachmentImage(solid(37, 23, 0xffff0000), QStringLiteral("red.png"));
    guest.chatSession->onChatSend("what is this?");
    QVERIFY2(guest.chatDock->attachedImages().isEmpty(), "the composer gives its pictures to the message");
    QTRY_COMPARE_WITH_TIMEOUT(int(mock.allBodies.size()), asked + 1, 8000);
    QList<QSize> sent;
    picturesIn(mock.allBodies.last(), sent);
    QVERIFY2(sent.contains(QSize(37, 23)), "the host's assistant takes the guest's picture as the turn's attachment");
    QVERIFY2(!sent.contains(QSize(11, 7)), "and none the host staged for its own message");
    QCOMPARE(host.chatDock->attachedImages().size(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(filled(guest) >= 1, 8000);
    QVERIFY2(filled(host) == 0, "the host's own card shows it as any message's attachment, not a fetched place");

    // A result the host's own answer made reaches the guest's card.
    mock.response = reply(QStringLiteral(
        "{\"version\":1,\"reply\":\"A take.\",\"variants\":[{\"label\":\"turned\",\"actions\":[{\"op\":\"rotate\",\"dir\":\"left\"}]}]}"));
    host.chatDock->clearAttachments();
    host.chatSession->onChatSend("make a turned take");
    QTRY_VERIFY_WITH_TIMEOUT(filled(guest) >= 2, 8000);

    // A picture the host does not hold: its place stays empty and says so.
    emit guest.pairing->chatEntryArrived({9000, QStringLiteral("assistant"), QStringLiteral("old"), QString(), false,
                                          {{QStringLiteral("abcd1234"), QStringLiteral("image/png")}}});
    QTRY_VERIFY_WITH_TIMEOUT(gone(guest).join('|').contains("no longer holds"), 8000);

    // Nothing of the shared chat is stored; its own chat comes back when it stops.
    const QByteArray held = QJsonDocument(host.chatSession->buildActiveChatDoc()).toJson();
    QVERIFY2(held.contains("mine before sharing") && !held.contains("what is this?") && !held.contains("make a turned take"),
             qPrintable(QString::fromUtf8(held)));
    host.pairing->setChatShare(false);
    QTRY_VERIFY_WITH_TIMEOUT(!bodies(host).join('|').contains("what is this?") && bodies(host).join('|').contains("mine before sharing"), 8000);
    QVERIFY(!host.chatSession->holdOwnChat);
    QVERIFY(!QJsonDocument(host.chatSession->buildActiveChatDoc()).toJson().contains("what is this?"));
    host.pairing->leave();
    QTRY_VERIFY(guest.pairing->state().status != QLatin1String("joined"));
  }
  // A guest's turn replays none of the host's earlier pictures (§6c): only its own turn's go to the model.
  void aGuestTurnReplaysNoEarlierHostPicture() {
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
    mock.response = reply(QStringLiteral("{\"version\":1,\"reply\":\"Noted.\",\"actions\":[]}"));
    host.chatSession->onChatSend("the host's own look");
    QTRY_COMPARE(bodies(host).size(), 2);
    QList<QSize> own;
    picturesIn(mock.allBodies.last(), own);
    QVERIFY2(!own.isEmpty(), "the host's own turn sends its picture");
    const QSize earlier = own.first();
    host.acts.rotateLeft->trigger();   // the guest's turn now shows it turned: `earlier` on its wire is the host's old look
    QTRY_VERIFY(host.canvas->imageWidth() < host.canvas->imageHeight());

    host.pairing->setChatShare(true);
    QTRY_VERIFY_WITH_TIMEOUT(guest.chatSession->sharedAssistant && guest.chatSession->sharedAssistant->ok.value_or(false), 8000);
    const int asked = int(mock.allBodies.size());
    guest.chatSession->onChatSend("what did you see before?");
    QTRY_COMPARE_WITH_TIMEOUT(int(mock.allBodies.size()), asked + 1, 8000);
    QList<QSize> sent;
    picturesIn(mock.allBodies.last(), sent);
    QVERIFY2(!sent.isEmpty() && !sent.contains(earlier), "a guest's turn carries its own picture, no earlier one of the host's");
    host.pairing->leave();
    QTRY_VERIFY(guest.pairing->state().status != QLatin1String("joined"));
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.pairChatPictures.gui.moc"
