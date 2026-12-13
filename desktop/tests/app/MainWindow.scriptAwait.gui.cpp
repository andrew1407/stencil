// MainWindow GUI e2e — a .stc script across the loads it waits on: an @source download and its
// @frame reload park the run with no nested loop under it, and the later edits land in order; while it
// is parked no other run (the console's included) or chat turn gets in.
// Shared ground (helpers, the loaded window, the motion pins) is in MainWindow.gui.hpp.
#include "../MainWindow.gui.hpp"
#include "../support/recordingSink.hpp"
#include "../support/heldImageServer.hpp"

namespace {

  QString writeScript(const QTemporaryDir& dir, const QString& text) {
    const QString path = QDir(dir.path()).filePath(QStringLiteral("loads.stc"));
    QFile f(path);
    if (f.open(QIODevice::WriteOnly)) f.write(text.toUtf8());
    return path;
  }

}  // namespace

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void scriptRunsAcrossItsLoads() {
    stencil::test::HeldImageServer http;
    QVERIFY(http.listen());
    QTemporaryDir dir;
    const QString path = writeScript(dir, QStringLiteral("@source %1:\n  @frame 3\n  @filter bw\n"
                                                         "  @rect (2,2) (6,6)\n").arg(http.url()));
    MainWindow win(nullptr, false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    auto owned = std::make_unique<stencil::test::RecordingSink>();
    stencil::test::RecordingSink* notices = owned.get();
    win.notify->setSystemSink(std::move(owned));
    win.notify->setChannel(stencil::gui::NotifyChannel::SYSTEM);

    win.parts.scriptHost.runScriptFromFile(path);
    QTRY_COMPARE(http.requests, 1);
    QVERIFY2(win.parts.popover.state.loops.isEmpty(), "the run waits with no nested loop under it");
    QCOMPARE(win.parts.popover.state.awaits.size(), qsizetype(1));
    QVERIFY(!win.canvas->hasImage());
    QVERIFY(!notices->shown.contains(QStringLiteral("Script executed successfully")));
    // The parked run holds the plan gate: a second run is refused, and so is a chat turn.
    QVERIFY2(win.chatSession->planRunning, "a parked script left the plan gate open");
    win.parts.scriptHost.runScriptFromFile(path);
    QCOMPARE(http.requests, 1);
    QVERIFY(notices->shown.contains(QStringLiteral("Wait for the running plan or script to finish")));
    QString consoleSaid;   // the console's run takes the same gate
    win.parts.console.runScript(QStringLiteral("@filter bw\n"), [&](const stencil::support::ConsoleOutput& out) {
      if (!out.lines.isEmpty()) consoleSaid = out.lines.first().text;
    });
    QVERIFY2(consoleSaid.startsWith(QStringLiteral("error: wait for")), qPrintable(consoleSaid));
    const auto historyBefore = win.chatSession->chatHistory.size();
    win.chatSession->onChatSend(QStringLiteral("now crop it"));
    QCOMPARE(win.chatSession->chatHistory.size(), historyBefore);

    http.release();   // this answer and the @frame reload's
    QTRY_VERIFY_WITH_TIMEOUT(notices->shown.contains(QStringLiteral("Script executed successfully")),
                             10000);
    QCOMPARE(http.requests, 2);
    QVERIFY(win.parts.popover.state.awaits.isEmpty());
    QVERIFY2(!win.chatSession->planRunning, "the finished run still holds the plan gate");
    QCOMPARE(win.canvas->effectiveOriginalImage().size(), QSize(20, 14));
    const QImage out = win.canvas->renderToImage(false);
    const QRgb px = out.pixel(out.width() - 2, out.height() - 2);
    QVERIFY2(qRed(px) == qGreen(px) && qGreen(px) == qBlue(px), "@filter landed on the loaded picture");
    QCOMPARE(int(win.canvas->allLines().size()), 1);
    beat();
  }

  // Closing the window under a parked run lets the gate go during teardown, after chatSession.
  void windowClosedUnderParkedRunTearsDownCleanly() {
    stencil::test::HeldImageServer http;
    QVERIFY(http.listen());
    QTemporaryDir dir;
    const QString path = writeScript(dir, QStringLiteral("@source %1:\n  @filter bw\n").arg(http.url()));
    auto win = std::make_unique<MainWindow>(nullptr, false);
    win->show();
    QVERIFY(QTest::qWaitForWindowExposed(win.get()));
    win->parts.scriptHost.runScriptFromFile(path);
    QTRY_COMPARE(http.requests, 1);
    QVERIFY(win->chatSession->planRunning);
    win.reset();
    http.release();
    beat();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.scriptAwait.gui.moc"
