// MainWindow GUI e2e — the shared chat between two paired windows (contracts/pair §6c): the host shares,
// the guest's own transcript leaves and the host's arrives by sender, a viewer's request is answered by
// the host's assistant with nothing changed and the reason said, an editor's edits, and unsharing puts
// the guest's own transcript back; and a host's flood of entries leaves a guest the newest
// caps.maxChatEntries. Browser twin: e2e/tests/browser/pair/pair-chat.spec.js. Loopback only.
#include "../../MainWindow.gui.hpp"
#include "../../../src/app/pair/PairController.hpp"
#include "../../../src/app/pair/PairTarget.hpp"
#include "fileStore.hpp"

#include <QDialog>
#include <QTimer>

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
    opts.secret = QStringLiteral("chat-secret");
    host.pairing->addGuestLink(hostEnd, opts);
    guest.pairing->join(guestEnd, opts.secret, [&joined](bool ok, QString) { joined = ok; });
    return waitFor([&joined] { return joined; }) && waitFor([&guest] { return guest.canvas->hasImage(); });
  }

  // Each card the dock shows, as "sender: body" (no sender: the body alone).
  static QStringList cards(MainWindow& w) {
    auto* area = w.chatDock->findChild<QScrollArea*>();
    QStringList out;
    if (!area || !area->widget()) return out;
    for (QFrame* card : area->widget()->findChildren<QFrame*>(QString(), Qt::FindDirectChildrenOnly)) {
      QString by, body;
      for (QLabel* l : card->findChildren<QLabel*>()) {
        if (l->objectName() == QLatin1String("chatMsgBy")) by = l->text();
        if (!l->property("chatBody").toString().isEmpty()) body = l->property("chatBody").toString();
      }
      if (!body.isEmpty()) out << (by.isEmpty() ? body : by + ": " + body);
    }
    return out;
  }

  static QByteArray planReply(const QString& reply, const QString& actions) {
    const QString content = QStringLiteral("{\"version\":1,\"reply\":\"%1\",\"actions\":%2}").arg(reply, actions);
    return QJsonDocument(QJsonObject{{"message", QJsonObject{{"content", content}}}}).toJson(QJsonDocument::Compact);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void sharedChatReplacesAndComesBack_data() {
    QTest::addColumn<QString>("mode");
    for (const char* m : {"particles", "slide", "transition", "none"}) QTest::newRow(m) << QString::fromLatin1(m);
  }

  // Under each motion mode, played: every card lands, none left mid-entrance.
  void sharedChatReplacesAndComesBack() {
    QFETCH(QString, mode);
    const auto motion = withMotion();
    MainWindow host(nullptr, false), guest(nullptr, false);
    for (MainWindow* w : {&host, &guest}) {
      w->resize(1100, 760);
      w->settings.motionMode = mode;
      w->applySettings(w->settings, /*persist=*/false);
    }
    QVERIFY(pairUp(host, guest));
    for (MainWindow* w : {&host, &guest}) {
      w->findChild<QAction*>("actChat")->setChecked(true);
      QTRY_VERIFY(w->chatDock->isVisible());
    }
    host.settings.llmProvider = "ollama";
    host.settings.llmBaseUrl = "http://localhost:11434";
    MockChatTransport mock;
    host.parts.chatAppliers.llmClient = std::make_unique<stencil::llm::LlmClient>(&mock);

    guest.chatSession->restoreChatFromDoc(stencil::gui::fileStore::buildChatDoc(
        QJsonArray{QJsonObject{{"role", "user"}, {"text", "my own note"}}}, 1));
    QTRY_COMPARE(cards(guest), QStringList{"my own note"});
    mock.response = planReply("Hello.", "[]");
    host.chatSession->onChatSend("host asked earlier");
    QTRY_COMPARE(cards(host).size(), 2);

    host.pairing->setChatShare(true);
    QTRY_COMPARE_WITH_TIMEOUT(cards(guest).size(), 2, 8000);
    QVERIFY2(cards(guest).at(0).endsWith(": host asked earlier") && cards(guest).at(1) == QLatin1String("Hello."),
             qPrintable(cards(guest).join(" | ")));
    QTRY_VERIFY(noneEntering(guest.chatDock->findChild<QScrollArea*>()->widget()));
    const QByteArray saved = QJsonDocument(guest.chatSession->buildActiveChatDoc()).toJson();
    QVERIFY2(saved.contains("my own note") && !saved.contains("host asked earlier"), "what it saves is its own chat, never the host's");
    // The host's assistant stands in for its own: its status, and its own settings greyed with why.
    QTRY_VERIFY(guest.chatSession->sharedAssistant && guest.chatSession->sharedAssistant->ok.value_or(false));
    QVERIFY(guest.chatSession->assistantLock().contains("shares its assistant chat"));
    QVERIFY(!guest.acts.assistantSettings->isEnabled());
    QVERIFY(!guest.chatDock->findChild<QToolButton*>("chatGear")->isEnabled());
    QVERIFY(!guest.chatDock->findChild<QAction*>("chatMoreSettings")->isEnabled());
    QVERIFY(host.acts.assistantSettings->isEnabled() && host.chatSession->assistantLock().isEmpty());

    // A viewer asks for an edit: the host's assistant answers, changes nothing, and says why.
    const QSize before = host.canvas->getImage().size();
    mock.response = planReply("Rotated.", "[{\"op\":\"rotate\",\"dir\":\"left\"}]");
    guest.chatSession->onChatSend("rotate it");
    QTRY_COMPARE_WITH_TIMEOUT(cards(guest).size(), 4, 8000);
    QVERIFY2(cards(guest).at(2).endsWith(": rotate it"), qPrintable(cards(guest).at(2)));
    QVERIFY2(cards(guest).at(3).contains("joined as a viewer, so nothing was changed"), qPrintable(cards(guest).at(3)));
    QCOMPARE(host.canvas->getImage().size(), before);
    QVERIFY2(host.chatSession->chatHistory.back().text.contains("nothing was changed"), "the model is replayed the turn as not done");
    QCOMPARE(mock.allBodies.size(), 2);   // the host's assistant answered; the guest's was never asked
    QVERIFY2(cards(host).size() == 4 && cards(host).at(2).endsWith(": rotate it"), qPrintable(cards(host).join(" | ")));

    // Made an editor, the same request edits.
    int id = 0;
    for (const auto& g : host.pairing->state().peers) if (!g.own) id = g.id;
    host.pairing->setGuestAccess(id, QStringLiteral("edit"));
    QTRY_COMPARE(guest.pairing->state().access, QStringLiteral("edit"));
    guest.chatSession->onChatSend("rotate it again");
    QTRY_COMPARE_WITH_TIMEOUT(host.canvas->getImage().size(), before.transposed(), 8000);

    // An editor's message still only edits the picture: a plan that also names a setting of the host's is refused whole.
    const QString theme = host.settings.themeMode;
    const QString other = theme == QLatin1String("dark") ? QStringLiteral("light") : QStringLiteral("dark");
    mock.response = planReply("Done.", QStringLiteral("[{\"op\":\"rotate\",\"dir\":\"left\"},{\"op\":\"theme\",\"mode\":\"%1\"}]").arg(other));
    guest.chatSession->onChatSend("turn it and switch the theme");
    QTRY_VERIFY_WITH_TIMEOUT(cards(guest).join('|').contains("can only edit the shared picture"), 8000);
    QCOMPARE(host.settings.themeMode, theme);
    QCOMPARE(host.canvas->getImage().size(), before.transposed());   // not even its allowed action ran
    QVERIFY2(!host.chatSession->chatHistory.at(host.chatSession->chatHistory.size() - 2).text.isEmpty() &&
                 host.chatSession->chatHistory.at(host.chatSession->chatHistory.size() - 2).peer,
             "a guest's words are marked as a peer's, never the host's own");

    host.pairing->setChatShare(false);
    QTRY_COMPARE_WITH_TIMEOUT(cards(guest), QStringList{"my own note"}, 8000);
    QVERIFY(!guest.chatSession->sharedAssistant && guest.acts.assistantSettings->isEnabled());
    QVERIFY(guest.chatDock->findChild<QToolButton*>("chatGear")->isEnabled());
    QTRY_VERIFY(noneEntering(guest.chatDock->findChild<QScrollArea*>()->widget()));
    host.pairing->leave();
    QTRY_VERIFY(guest.pairing->state().status != QLatin1String("joined"));
  }

  // The edges: an open settings window closes as the host starts sharing and no door opens another;
  // a host's clear restarts the guest's transcript but keeps its own set aside and the status known;
  // the pairing ending frees the guest — its own chat and settings back.
  void sharedChatEdges() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    host.resize(1100, 760);
    guest.resize(1100, 760);
    QVERIFY(pairUp(host, guest));
    guest.findChild<QAction*>("actChat")->setChecked(true);
    QTRY_VERIFY(guest.chatDock->isVisible());
    guest.chatSession->restoreChatFromDoc(stencil::gui::fileStore::buildChatDoc(
        QJsonArray{QJsonObject{{"role", "user"}, {"text", "my own note"}}}, 1));

    QTimer::singleShot(400, &host, [&host] { host.pairing->setChatShare(true); });
    QTimer::singleShot(9000, [] {   // a watchdog: the window must have closed long before
      for (QWidget* w : QApplication::topLevelWidgets())
        if (auto* d = qobject_cast<QDialog*>(w); d && d->isVisible()) d->reject();
    });
    QElapsedTimer t;
    t.start();
    guest.parts.dialogs.openAssistantSettings();   // modal until the lock closes it
    QVERIFY2(t.elapsed() < 6000, "the open settings window closed as the host started sharing");
    QTRY_VERIFY(guest.chatSession->sharedAssistant && guest.chatSession->sharedAssistant->ok.has_value());
    t.restart();
    guest.parts.dialogs.openAssistantSettings();
    QVERIFY2(t.elapsed() < 1000, "and no door opens another while it shares");

    host.chatSession->chatMirror(QStringLiteral("You"), QStringLiteral("before the clear"), false);
    QTRY_COMPARE(cards(guest).size(), 1);
    const std::optional<bool> known = guest.chatSession->sharedAssistant->ok;
    host.chatSession->onChatClear();
    QTRY_COMPARE(cards(guest).size(), 0);
    QVERIFY2(guest.chatSession->sharedAssistant && guest.chatSession->sharedAssistant->ok == known, "the status stays known");
    QVERIFY(QJsonDocument(guest.chatSession->buildActiveChatDoc()).toJson().contains("my own note"));

    // Past the host's log bound its oldest rows are trimmed: each new row still reaches the guest as its own entry.
    for (int i = 0; i < 40; ++i) host.chatSession->chatMirror(QStringLiteral("You"), QStringLiteral("row %1").arg(i), false);
    QTRY_COMPARE_WITH_TIMEOUT(cards(guest).size(), 40, 8000);
    QVERIFY2(cards(guest).first().endsWith(": row 0") && cards(guest).last().endsWith(": row 39"), qPrintable(cards(guest).last()));
    // An error row names the host's provider and endpoint: its words stay on the host.
    host.chatSession->chatMirror(QStringLiteral("Error"), QStringLiteral("Ollama at http://10.0.0.5:11434: refused"), true);
    QTRY_COMPARE_WITH_TIMEOUT(cards(guest).size(), 41, 8000);
    QVERIFY2(!cards(guest).last().contains("10.0.0.5"), qPrintable(cards(guest).last()));

    host.pairing->leave();
    QTRY_VERIFY(guest.pairing->state().status != QLatin1String("joined"));
    QTRY_VERIFY(!guest.chatSession->sharedAssistant);
    QVERIFY(guest.acts.assistantSettings->isEnabled() && guest.chatSession->assistantLock().isEmpty());
    QTRY_COMPARE(cards(guest), QStringList{"my own note"});
  }

  // A host that sends past caps.maxChatEntries never grows the guest's dock: the oldest cards leave.
  void aFloodOfEntriesKeepsTheNewest() {
    MainWindow guest(nullptr, false);
    guest.resize(1100, 760);
    guest.show();
    guest.findChild<QAction*>("actChat")->setChecked(true);
    QTRY_VERIFY(guest.chatDock->isVisible());
    emit guest.pairing->chatShared(true);   // the host's transcript takes the dock
    const int cap = pair::config().caps.maxChatEntries;
    for (int i = 1; i <= cap + 7; ++i)
      emit guest.pairing->chatEntryArrived({i, QStringLiteral("assistant"), QStringLiteral("entry %1").arg(i), QString(), false, {}});
    QTRY_COMPARE_WITH_TIMEOUT(cards(guest).size(), cap, 8000);
    QCOMPARE(cards(guest).first(), QStringLiteral("entry 8"));
    QCOMPARE(cards(guest).last(), QStringLiteral("entry %1").arg(cap + 7));
    emit guest.pairing->chatEntryArrived({1, QStringLiteral("assistant"), QStringLiteral("entry 1 again"), QString(), false, {}});
    QTRY_COMPARE_WITH_TIMEOUT(cards(guest).size(), cap, 8000);   // an id sent again past the bound still adds none
    emit guest.pairing->chatShared(false);
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.pairChat.gui.moc"
