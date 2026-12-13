// MainWindow GUI e2e — the assistant's server ops through the window's real plan target (contract §10):
// a disconnect naming no live connection and a connect naming no saved server are refused in words and
// touch no connection; a disconnect naming the live one drops it.
// Shared ground (helpers, the loaded window, the motion pins) is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "../../support/connectNow.hpp"
#include "../../support/mockRest.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static QByteArray planOf(const QString& action) {
    const QString plan = QStringLiteral("{\"version\":1,\"reply\":\"On it.\",\"actions\":[%1]}").arg(action);
    return QJsonDocument(QJsonObject{{"message", QJsonObject{{"content", plan}}}}).toJson(QJsonDocument::Compact);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void anUnknownServerIsRefusedAndTheLiveOneKept() {
    stencil::test::MockRest rest;
    QVERIFY(rest.listen());
    MainWindow win(nullptr, false);
    win.resize(1100, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QString err;
    QVERIFY2(stencil::test::connectNow(*win.ensureConnections(), rest.url(), QString(), err), qPrintable(err));
    win.settings.llmProvider = "ollama";
    win.settings.llmBaseUrl = "http://localhost:11434";
    MockChatTransport mock;
    win.parts.chatAppliers.llmClient = std::make_unique<stencil::llm::LlmClient>(&mock);
    auto* dock = win.chatDock;
    QVERIFY(dock);

    mock.queue.append(planOf(QStringLiteral("{\"op\":\"disconnect\",\"server\":\"nowhere.example\"}")));
    win.chatSession->onChatSend("disconnect from nowhere");
    QTRY_VERIFY(!dock->isBusy());
    QTRY_VERIFY2(chatTranscriptHas(dock, "unknown server \"nowhere.example\""), "the refusal is said in words");
    QCOMPARE(win.ensureConnections()->urls(), QStringList{rest.url()});

    mock.queue.append(planOf(QStringLiteral("{\"op\":\"connect\",\"server\":\"http://unsaved.example:9\"}")));
    win.chatSession->onChatSend("connect to my other server");
    QTRY_VERIFY(!dock->isBusy());
    QTRY_VERIFY2(chatTranscriptHas(dock, "only a server you have already saved"), "an unsaved server is refused");
    QCOMPARE(win.ensureConnections()->urls(), QStringList{rest.url()});

    mock.queue.append(planOf(QStringLiteral("{\"op\":\"disconnect\",\"server\":\"%1\"}").arg(rest.url())));
    win.chatSession->onChatSend("disconnect from the live one");
    QTRY_VERIFY(!dock->isBusy());
    QTRY_VERIFY2(win.ensureConnections()->urls().isEmpty(), "the live connection named is dropped");
    beat();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.chatServerOps.gui.moc"
