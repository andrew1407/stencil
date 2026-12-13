// MainWindow GUI e2e — a server-linked window's layout push against an in-process REST stand-in: a push
// that meets a peer's newer version re-reads it, merges both sets of lines and lands; a refused push (401)
// leaves the session expired and says the save failed; a server fault (500) says so and keeps the session;
// with sync off an edit sends nothing; and every request carries the session's bearer.
// Shared ground is in coEditGui.hpp, over MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "../../support/connectNow.hpp"
#include "coEditGui.hpp"
#include "../../../src/app/remote/RemoteSyncController.hpp"
#include <QLabel>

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
  static QPointer<MainWindow> openLinked(stencil::test::MockRest& mock, const QString& credential = QString()) {
    seedProject(mock, QStringLiteral("p1"), QStringLiteral("Shared"));
    QPointer<MainWindow> win = newShownWindow();
    win->settings.syncToServer = true;
    QString err;
    if (!stencil::test::connectNow(*win->ensureConnections(), mock.url(), credential, err)) return {};
    win->remoteSync->setResultTiming(50, 600000);
    win->projectHost.flows.openServerProject(mock.url(), QStringLiteral("p1"));
    return win;
  }

  static bool settled(MainWindow& w) { return w.canvas->hasImage() && !w.remote.reloading && !w.remote.pushing; }

  static bool toastSays(MainWindow& w, const QString& words) {
    const QLabel* t = w.notify->toasts()->lastToast();
    return t && t->text().contains(words);
  }

  static stencil::net::ServerClient::Status statusOf(MainWindow& w, const stencil::test::MockRest& mock) {
    const stencil::net::ServerClient* c = w.ensureConnections()->find(mock.url());
    return c ? c->getStatus() : stencil::net::ServerClient::Status::ERROR;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aPushThatMeetsAPeersWriteMergesAndLands() {
    stencil::test::MockRest mock;
    QVERIFY(mock.listen());
    QPointer<MainWindow> win = openLinked(mock);
    QVERIFY(win);
    QTRY_VERIFY(settled(*win));
    // A peer's write lands behind this window's back: a line of its own, one version on.
    stencil::test::MockProject& p = mock.projects[QStringLiteral("p1")];
    p.layout = layoutOf({lineAt(60)});
    ++p.version;
    win->canvas->commitLines({lineAt(20)});
    QTRY_COMPARE(mock.puts, 1);
    QCOMPARE(mock.putAttempts, 2);   // the first met the peer's version (409), the re-read one landed
    QCOMPARE(serverLines(mock), 2);
    QTRY_COMPARE(static_cast<int>(win->canvas->allLines().size()), 2);
    QVERIFY2(!toastSays(*win, QStringLiteral("edited elsewhere")), "a merged conflict is no failure");
    win->close();
    QTRY_VERIFY(win.isNull());
  }

  void aRefusedPushExpiresTheSessionAndSaysSo() {
    stencil::test::MockRest mock;
    QVERIFY(mock.listen());
    QPointer<MainWindow> win = openLinked(mock);
    QVERIFY(win);
    QTRY_VERIFY(settled(*win));
    mock.putStatus = 401;
    win->canvas->commitLines({lineAt(20)});
    QTRY_VERIFY(toastSays(*win, QStringLiteral("Server save failed")));
    QCOMPARE(statusOf(*win, mock), stencil::net::ServerClient::Status::EXPIRED);
    QCOMPARE(mock.puts, 0);
    win->close();
    QTRY_VERIFY(win.isNull());
  }

  void aServerFaultOnPushSaysSoAndKeepsTheSession() {
    stencil::test::MockRest mock;
    QVERIFY(mock.listen());
    QPointer<MainWindow> win = openLinked(mock);
    QVERIFY(win);
    QTRY_VERIFY(settled(*win));
    mock.putStatus = 500;
    win->canvas->commitLines({lineAt(20)});
    QTRY_VERIFY(toastSays(*win, QStringLiteral("Server save failed")));
    QCOMPARE(statusOf(*win, mock), stencil::net::ServerClient::Status::CONNECTED);
    QCOMPARE(mock.putAttempts, 1);   // a fault is no conflict: nothing re-read, nothing retried
    win->close();
    QTRY_VERIFY(win.isNull());
  }

  void withSyncOffAnEditSendsNothing() {
    stencil::test::MockRest mock;
    QVERIFY(mock.listen());
    QPointer<MainWindow> win = openLinked(mock);
    QVERIFY(win);
    QTRY_VERIFY(settled(*win));
    win->settings.syncToServer = false;
    win->canvas->commitLines({lineAt(20)});
    QTest::qWait(800);   // past the push debounce: an absence has no event to wait for
    QCOMPARE(mock.putAttempts, 0);
    QCOMPARE(serverLines(mock), 0);
    win->settings.syncToServer = true;   // the close would flush otherwise-kept edits only with sync on
    win->close();
    QTRY_VERIFY(win.isNull());
  }

  void everyRequestCarriesTheSessionBearer() {
    stencil::test::MockRest mock;
    QVERIFY(mock.listen());
    mock.requiredBearer = QStringLiteral("tok");   // what the stand-in's /auth/token mints
    QPointer<MainWindow> win = openLinked(mock, QStringLiteral("cred"));
    QVERIFY(win);
    QTRY_VERIFY(settled(*win));
    QVERIFY(win->canvas->hasImage());   // the open's reads were let through
    const int refusedBefore = mock.refusals;   // the sign-in may try the credential itself as a bearer first
    win->canvas->commitLines({lineAt(20)});
    QTRY_COMPARE(mock.puts, 1);
    QCOMPARE(mock.lastAuthorization, QStringLiteral("Bearer tok"));
    QCOMPARE(mock.refusals, refusedBefore);
    win->close();
    QTRY_VERIFY(win.isNull());
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.coEditSync.gui.moc"
