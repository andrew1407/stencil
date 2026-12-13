// MainWindow GUI e2e — closing a server-linked window against an in-process REST stand-in: a
// layout push still inside its debounce goes out first, a push in flight holds the close until
// its PUT lands, a replace whose connection drops mid-upload still lands its push, a replace under a
// PUT waits for it and never reaches a project opened meanwhile, and an assistant blank over the
// project asks before it replaces the picture.
// Shared ground is in coEditGui.hpp, over MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "../../support/connectNow.hpp"
#include "coEditGui.hpp"
#include "../../../src/app/remote/RemoteSyncController.hpp"

namespace {

  int serverLines(stencil::test::MockRest& mock) {
    int w = 0, h = 0;
    return static_cast<int>(
        stencil::gui::fileStore::parseLayoutJson(mock.projects[QStringLiteral("p1")].layout, w, h).size());
  }

}  // namespace

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // The friend reaches the window's private hub, so this lives on the test class.
  static QPointer<MainWindow> openLinked(stencil::test::MockRest& mock) {
    seedProject(mock, QStringLiteral("p1"), QStringLiteral("Shared"));
    QPointer<MainWindow> win = newShownWindow();
    win->settings.syncToServer = true;
    QString err;
    if (!stencil::test::connectNow(*win->ensureConnections(), mock.url(), QString(), err)) return {};
    win->remoteSync->setResultTiming(50, 600000);
    win->projectHost.flows.openServerProject(mock.url(), QStringLiteral("p1"));
    return win;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void closeSendsThePushStillInItsDebounce() {
    stencil::test::MockRest mock;
    QVERIFY(mock.listen());
    QPointer<MainWindow> win = openLinked(mock);
    QVERIFY(win);
    QTRY_VERIFY(win->canvas->hasImage());
    QTRY_VERIFY(!win->remote.reloading);
    win->canvas->commitLines({lineAt(20)});
    QCOMPARE(mock.puts, 0);
    win->close();
    QTRY_COMPARE(mock.puts, 1);
    QCOMPARE(serverLines(mock), 1);
    QTRY_VERIFY(win.isNull());
  }

  void closeWaitsForThePushInFlight() {
    stencil::test::MockRest mock;
    QVERIFY(mock.listen());
    QPointer<MainWindow> win = openLinked(mock);
    QVERIFY(win);
    QTRY_VERIFY(win->canvas->hasImage());
    QTRY_VERIFY(!win->remote.reloading);
    mock.holdPuts = true;
    win->canvas->commitLines({lineAt(20)});
    QTRY_COMPARE(mock.heldOriginals.size(), 1);   // the PUT is on the wire, unanswered
    QVERIFY(win->remote.pushing);
    win->close();
    QTest::qWait(300);
    QVERIFY2(!win.isNull(), "the window closed under its in-flight push");
    QVERIFY(win->isHidden());
    mock.releasePuts();
    QTRY_COMPARE(mock.puts, 1);
    QCOMPARE(serverLines(mock), 1);
    QTRY_VERIFY(win.isNull());
  }

  // A picture's upload cut off by its connection's drop answers nothing; the push still lands, or every
  // later save would wait on it for ever.
  void aReplaceWhoseConnectionDropsStillLands() {
    stencil::test::MockRest mock;
    QVERIFY(mock.listen());
    QPointer<MainWindow> win = openLinked(mock);
    QVERIFY(win);
    QTRY_VERIFY(win->canvas->hasImage());
    QTRY_VERIFY(!win->remote.reloading);
    mock.holdUploads = true;
    int landed = 0;
    win->parts.sourceOpener.replaceServerOriginal([&landed] { ++landed; });
    QTRY_COMPARE(mock.heldOriginals.size(), 1);
    QVERIFY(win->remote.pushing);
    win->remote.conns()->disconnectFrom(mock.url());
    QTRY_VERIFY2(!win->remote.pushing && landed == 1, "the dropped upload's push lands, its save with it");
    win->close();
    QTRY_VERIFY(win.isNull());
  }

  // A replace started under a layout PUT waits for it: its own landing never frees the poll while the PUT is out.
  void aReplaceWaitsForThePushInFlight() {
    stencil::test::MockRest mock;
    QVERIFY(mock.listen());
    QPointer<MainWindow> win = openLinked(mock);
    QVERIFY(win);
    QTRY_VERIFY(win->canvas->hasImage());
    QTRY_VERIFY(!win->remote.reloading);
    mock.holdPuts = true;
    win->canvas->commitLines({lineAt(20)});
    QTRY_COMPARE(mock.heldOriginals.size(), 1);
    int landed = 0;
    win->parts.sourceOpener.replaceServerOriginal([&landed] { ++landed; });
    QTest::qWait(400);
    QVERIFY2(win->remote.pushing && landed == 0, "the replace waits: the PUT in flight still holds the link");
    mock.releasePuts();
    QTRY_VERIFY2(landed == 1 && !win->remote.pushing, "then it runs, and lands");
    QCOMPARE(mock.puts, 1);
    QCOMPARE(serverLines(mock), 1);
    win->close();
    QTRY_VERIFY(win.isNull());
  }

  // A queued replace belongs to the project it was asked over: with another opened meanwhile, it uploads
  // nothing there.
  void aQueuedReplaceNeverReachesTheNextProject() {
    stencil::test::MockRest mock;
    QVERIFY(mock.listen());
    QPointer<MainWindow> win = openLinked(mock);
    QVERIFY(win);
    QTRY_VERIFY(win->canvas->hasImage());
    QTRY_VERIFY(!win->remote.reloading);
    const QByteArray otherOriginal = seedProject(mock, QStringLiteral("p2"), QStringLiteral("Other"), Qt::red).original;
    mock.holdPuts = true;
    win->canvas->commitLines({lineAt(20)});
    QTRY_COMPARE(mock.heldOriginals.size(), 1);
    int landed = 0;
    win->parts.sourceOpener.replaceServerOriginal([&landed] { ++landed; });
    win->remote.session->getLink().bind(mock.url(), QStringLiteral("p2"), QStringLiteral("Other"), QString(), 1);
    mock.releasePuts();
    QTRY_VERIFY(landed == 1 && !win->remote.pushing);
    QTest::qWait(200);
    QCOMPARE(mock.projects[QStringLiteral("p2")].original, otherOriginal);
    win->close();
    QTRY_VERIFY(win.isNull());
  }

  // An assistant blank over a server project would replace its picture for every peer: it asks first,
  // as the Open dialog does, and a Cancel leaves the picture as it was.
  void anAssistantBlankOverAServerProjectAsksFirst() {
    stencil::test::MockRest mock;
    QVERIFY(mock.listen());
    QPointer<MainWindow> win = openLinked(mock);
    QVERIFY(win);
    QTRY_VERIFY(win->canvas->hasImage());
    const qint64 shown = win->canvas->getImage().cacheKey();
    QString err;
    dismissModal(QStringLiteral("Cancel"));
    QVERIFY(!stencil::gui::ChatPlanTarget(*win).newBlank(QStringLiteral("#00ff00"), QString(), 0, 0, &err));
    QVERIFY2(err.contains(QStringLiteral("declined")), qPrintable(err));
    QCOMPARE(win->canvas->getImage().cacheKey(), shown);
    dismissModal(QStringLiteral("Replace"));
    QVERIFY(stencil::gui::ChatPlanTarget(*win).newBlank(QStringLiteral("#00ff00"), QString(), 0, 0, &err));
    QTRY_VERIFY(win->canvas->getImage().cacheKey() != shown);
    win->close();
    QTRY_VERIFY(win.isNull());
  }

  // Forgetting the linked server takes its token with it: the live feed (REST port + 1) hangs up
  // and never dials back.
  void forgettingTheLinkedServerStopsItsFeed() {
    stencil::test::MockRest mock;
    QVERIFY(mock.listen());
    QTcpServer feed;
    QVERIFY(feed.listen(QHostAddress::LocalHost, mock.server.serverPort() + 1));
    int dials = 0;
    QPointer<QTcpSocket> peer;
    QObject::connect(&feed, &QTcpServer::newConnection, [&] {
      while (QTcpSocket* s = feed.nextPendingConnection()) {
        ++dials;
        peer = s;
      }
    });
    QPointer<MainWindow> win = openLinked(mock);
    QVERIFY(win);
    QTRY_VERIFY(win->canvas->hasImage());
    QTRY_VERIFY(peer && peer->state() == QAbstractSocket::ConnectedState);
    win->remote.conns()->disconnectFrom(mock.url());
    QTRY_VERIFY(!peer || peer->state() != QAbstractSocket::ConnectedState);
    const int before = dials;
    QTest::qWait(3500);   // past LiveFeed's 3 s redial
    QCOMPARE(dials, before);
    win->close();
    QTRY_VERIFY(win.isNull());
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.coEditClose.gui.moc"
