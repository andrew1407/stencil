// MainWindow GUI e2e — The chat in fullscreen as things move: only an edge brings a panel back, an unpinned chat moved
// to another edge waits there unseen (the old edge's group never calls it back), a moved pinned chat slides the
// canvas without a jump, and the reveals lie over a picture that keeps its place. Browser twin:
// browser/tests/ui/fullscreen/zones.test.js. Shared ground is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "../../steppedFrames.gui.hpp"
#include "ChatFullscreen.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  // The chat open and docked at `area`, then fullscreen in the window; false where the pointer cannot be warped.
  static bool enter(MainWindow& win, Qt::DockWidgetArea area) {
    win.resize(1200, 800);
    win.show();
    if (!QTest::qWaitForWindowExposed(&win)) return false;
    win.acts.chat->setChecked(true);
    if (!QTest::qWaitFor([&win] { return win.chatDock->isVisible(); }, 2000)) return false;
    win.parts.chatDockHost.dockChatTo(area);
    if (!QTest::qWaitFor([&win, area] { return win.dockWidgetArea(win.chatDock) == area && win.chatDock->isVisible(); }, 2000)) return false;
    const QPoint mid = win.mapToGlobal(QPoint(win.width() / 2, win.height() / 2));
    QCursor::setPos(mid);
    if (QCursor::pos() != mid) return false;
    win.parts.fullscreen.toggleFullscreenKind(/*inWindow=*/true);
    return QTest::qWaitFor([&win] { return bool(win.parts.fullscreen.state.active); }, 2000);
  }
  static void pointAt(MainWindow& win, QPoint at) {
    QCursor::setPos(win.mapToGlobal(at));
    win.parts.fullscreen.fsHoverTick();
    QTest::qWait(450);
  }
  static QToolButton* lockOf(MainWindow& win) { return win.chatDock->findChild<QToolButton*>(QStringLiteral("chatFsLock")); }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // Only an edge brings the rows, the panel or an unpinned chat back: the pointer over where one stood as it left (or
  // after) is not on it (browser fullscreen/panels.js pause).
  void aHoverWhereAPanelStoodNeverBringsItBack() {
    MainWindow win(nullptr, false);
    if (!enter(win, Qt::LeftDockWidgetArea)) QSKIP("the pointer cannot be warped here");
    lockOf(win)->click();
    pointAt(win, QPoint(win.width() / 2, 3));
    QVERIFY(win.parts.fullscreen.state.barsShown);
    QToolBar* row = win.parts.fullscreen.state.bars.first();
    const QPoint onRow = row->mapTo(&win, row->rect().center());
    pointAt(win, QPoint(win.width() / 2, win.height() - 40));
    QVERIFY(!win.parts.fullscreen.state.barsShown);
    pointAt(win, onRow);
    QVERIFY2(!win.parts.fullscreen.state.barsShown, "the rows stay away under a pointer where they stood");
    pointAt(win, QPoint(3, win.height() / 2));
    QTRY_VERIFY(win.chatDock->isVisible() && !win.parts.fullscreen.state.chat->isAway());
    const QPoint onChat(win.chatDock->mapTo(&win, win.chatDock->rect().center()));
    pointAt(win, QPoint(win.width() - 60, win.height() / 2));
    QVERIFY(win.parts.fullscreen.state.chat->isAway());
    pointAt(win, onChat);
    QVERIFY2(win.parts.fullscreen.state.chat->isAway(), "and so does the chat");
  }

  void anUnpinnedChatMovedToAnotherEdgeLeavesWithoutShowingThere() {
    MainWindow win(nullptr, false);
    if (!enter(win, Qt::LeftDockWidgetArea)) QSKIP("the pointer cannot be warped here");
    lockOf(win)->click();
    pointAt(win, QPoint(3, win.height() / 2));
    QTRY_VERIFY(win.chatDock->isVisible());
    win.parts.chatDockHost.dockChatTo(Qt::RightDockWidgetArea);
    QVERIFY2(win.parts.fullscreen.state.chat->isAway(), "it leaves through the old edge");
    QTRY_COMPARE(win.dockWidgetArea(win.chatDock), Qt::RightDockWidgetArea);
    QVERIFY2(!win.chatDock->isVisible(), "and waits at the new one, unseen");
    QVERIFY(win.acts.chat->isChecked());
  }
  // With motion on, a chat moved to another edge slides the canvas one way to where it stays: the grow-in reused the
  // old edge's size across axes and the layout then fell back to its own, so the canvas jumped at the end.
  void aMovedChatSlidesTheCanvasWithoutAJump() {
    const auto motion = withMotion();
    const SteppedFrames frames;   // a sample is one frame of the slide, however loaded the machine
    MainWindow win(nullptr, false);
    if (!enter(win, Qt::RightDockWidgetArea)) QSKIP("the pointer cannot be warped here");
    for (Qt::DockWidgetArea to : {Qt::TopDockWidgetArea, Qt::LeftDockWidgetArea}) {
      const bool vertical = to == Qt::TopDockWidgetArea;
      QList<int> at;
      {
        const auto sampler = SteppedFrames::eachFrame([&] {
          const QPoint p = win.scroll->mapTo(&win, QPoint(0, 0));
          at << (vertical ? p.y() : p.x());
        });
        win.parts.chatDockHost.dockChatTo(to);
        QVERIFY(SteppedFrames::waitMs(900));   // the motions' own clock, past the slide's end
        QVERIFY(awaitAnim(win.parts.chatDockHost.chatAnim, 20000));
      }
      int turns = 0, last = 0;
      for (int i = 1; i < at.size(); ++i) {
        const int d = at[i] - at[i - 1];
        if (d != 0 && last != 0 && (d > 0) != (last > 0)) ++turns;
        if (d != 0) last = d;
      }
      QVERIFY2(turns == 0, qPrintable(QStringLiteral("the canvas turned back %1 time(s)").arg(turns)));
      QTest::qWait(400);
      const QPoint settled = win.scroll->mapTo(&win, QPoint(0, 0));
      QCOMPARE(vertical ? settled.y() : settled.x(), at.last());
    }
  }
  // Moved from the right while the pointer stays over the list there: the old edge's group must not call it back
  // before it is placed at the new edge (it reappeared on the right and never moved).
  void anUnpinnedChatMovedFromBesideTheListGoesToItsNewEdge() {
    MainWindow win(nullptr, false);
    if (!enter(win, Qt::RightDockWidgetArea)) QSKIP("the pointer cannot be warped here");
    lockOf(win)->click();
    pointAt(win, QPoint(win.width() - 3, win.height() / 2));
    QTRY_VERIFY(win.chatDock->isVisible() && win.parts.fullscreen.state.panelShown);
    const QPoint onList = win.selPanel->mapTo(&win, win.selPanel->rect().center());
    pointAt(win, onList);
    win.parts.chatDockHost.dockChatTo(Qt::LeftDockWidgetArea);
    for (int i = 0; i < 12; ++i) pointAt(win, onList + QPoint(0, i % 3));
    QTRY_COMPARE(win.dockWidgetArea(win.chatDock), Qt::LeftDockWidgetArea);
    QVERIFY2(win.parts.fullscreen.state.chat->isAway(), "and waits there for its own band");
  }
  // The rows, the panel and an unpinned chat come in OVER the picture, as the browser's overlays do: it keeps its
  // place under them (it jumped by their size), and only a pinned chat takes room from it.
  void revealsLieOverThePictureWhichStaysPut() {
    for (Qt::DockWidgetArea area : {Qt::RightDockWidgetArea, Qt::TopDockWidgetArea, Qt::LeftDockWidgetArea}) {
      MainWindow win(nullptr, false);
      QVERIFY(openLoaded(win));
      if (!enter(win, area)) QSKIP("the pointer cannot be warped here");
      lockOf(win)->click();
      pointAt(win, QPoint(win.width() / 2, win.height() / 2));
      QTest::qWait(500);
      const auto at = [&win] { return win.canvas->mapTo(&win, QPoint(0, 0)); };
      const QPoint rest = at();
      const auto still = [&rest, &at] { return (at() - rest).manhattanLength() <= 2; };
      pointAt(win, QPoint(win.width() / 2, 3));
      QVERIFY2(still(), "the rows moved the picture");
      pointAt(win, QPoint(win.width() / 2, win.height() / 2));
      pointAt(win, QPoint(win.width() - 3, win.height() / 2));
      QVERIFY2(still(), "the panel moved the picture");
      pointAt(win, QPoint(win.width() / 2, win.height() / 2));
      pointAt(win, QPoint(3, win.height() / 2));
      QVERIFY2(still(), "an unpinned chat moved the picture");
    }
  }
  // An unpinned chat at the left (or bottom) edge comes in once under a pointer resting in the band: sliding in from
  // 0 wide it was not under the pointer yet, hid at once and came again (repeated openings, a narrowed chat).
  void anUnpinnedSideChatComesInOnceUnderARestingPointer() {
    const auto motion = withMotion();
    MainWindow win(nullptr, false);
    win.resize(1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.acts.chat->setChecked(true);
    QTRY_VERIFY(win.chatDock->isVisible());
    win.parts.chatDockHost.dockChatTo(Qt::LeftDockWidgetArea);
    QTest::qWait(900);
    awaitAnim(win.parts.chatDockHost.chatAnim, 20000);
    win.parts.fullscreen.state.pointer = win.mapToGlobal(QPoint(win.width() / 2, win.height() / 2));
    win.parts.fullscreen.toggleFullscreenKind(true);
    QTest::qWait(900);
    QTRY_VERIFY_WITH_TIMEOUT(!win.parts.fullscreen.state.zoomAnim && !win.parts.chatDockHost.chatAnim, 20000);
    lockOf(win)->click();
    win.parts.fullscreen.fsHoverTick();
    QTRY_VERIFY(win.parts.fullscreen.state.chat->isAway());
    QTest::qWait(600);
    int flips = 0;
    bool was = true;
    for (int i = 0; i < 80; ++i) {
      win.parts.fullscreen.state.pointer = win.mapToGlobal(QPoint(1 + i % 4, win.height() / 2));
      win.parts.fullscreen.fsHoverTick();
      if (win.parts.fullscreen.state.chat->isAway() != was) { ++flips; was = !was; }
      QTest::qWait(16);
    }
    win.parts.fullscreen.state.pointer.reset();
    QCOMPARE(flips, 1);
    QVERIFY(win.chatDock->isVisible());
  }

  // Inside one revealed surface another edge's band is not crossed: the right edge from inside the rows brings no
  // panel, the top edge from inside the panel no rows (browser zones.js shownUnder).
  void anEdgeReachedFromInsideARevealedSurfaceRevealsNothingElse() {
    MainWindow win(nullptr, false);
    win.resize(1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.parts.fullscreen.toggleFullscreenKind(true);
    QTRY_VERIFY(win.parts.fullscreen.state.active);
    const auto at = [&win](QPoint p) { win.parts.fullscreen.state.pointer = win.mapToGlobal(p); win.parts.fullscreen.fsHoverTick(); QTest::qWait(300); };
    at(QPoint(win.width() / 2, 3));
    QTRY_VERIFY(win.parts.fullscreen.state.barsShown);
    at(QPoint(win.width() - 3, 30));
    QVERIFY2(win.parts.fullscreen.state.barsShown && !win.parts.fullscreen.state.panelShown, "from inside the rows the right edge brought the panel");
    at(QPoint(win.width() / 2, win.height() / 2));
    at(QPoint(win.width() - 3, win.height() / 2));
    QTRY_VERIFY(win.parts.fullscreen.state.panelShown && !win.parts.fullscreen.state.barsShown);
    at(QPoint(win.width() - 60, 3));
    QVERIFY2(win.parts.fullscreen.state.panelShown && !win.parts.fullscreen.state.barsShown, "from inside the panel the top edge brought the rows");
    win.parts.fullscreen.state.pointer.reset();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.fullscreenChatMotion.gui.moc"
