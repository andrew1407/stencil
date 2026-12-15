// MainWindow GUI e2e — The chat in fullscreen: its lock beside the placement arrows (shown in fullscreen only,
// pinned by default, disabled for a float); pinned beside the panel it holds the panel up and never reveals it;
// unpinned it leaves the canvas, comes in from its edge and stays open throughout. Browser twin:
// browser/tests/ui/fullscreen/zones.test.js. Shared ground is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "ChatFullscreen.hpp"

#include <QShortcutEvent>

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

  void theLockShowsInFullscreenOnlyAndIsPinnedByDefault() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QToolButton* lock = lockOf(win);
    QVERIFY2(lock, "the lock stands in the placement row");
    QCOMPARE(lock->parentWidget()->layout()->indexOf(lock), 0);
    QVERIFY2(lock->isHidden(), "outside fullscreen there is no lock");
    MainWindow other(nullptr, false);
    if (!enter(other, Qt::RightDockWidgetArea)) QSKIP("the pointer cannot be warped here");
    QToolButton* live = lockOf(other);
    QVERIFY(!live->isHidden() && live->isEnabled() && live->property("pinned").toBool());
    // Pinned, it wears the current placement arrow's look; unpinned, none (browser .chat-dock-btn-active).
    QToolButton* current = nullptr;
    for (auto* b : live->parentWidget()->findChildren<QToolButton*>())
      if (b != live && b->property("placementActive").toBool()) current = b;
    QVERIFY2(current && !current->styleSheet().isEmpty(), "the current placement arrow is marked");
    QCOMPARE(live->styleSheet(), current->styleSheet());
    QVERIFY(live->property("placementActive").toBool());
    live->click();
    QVERIFY2(live->styleSheet().isEmpty() && !live->property("placementActive").toBool(), "unpinned it is a plain glyph");
    live->click();
    other.chatDock->setFloating(true);
    QTRY_VERIFY2(!lockOf(other)->isEnabled(), "a float has no edge: the lock is disabled");
    QVERIFY2(lockOf(other)->toolTip().contains(QStringLiteral("floating chat")), "and its tooltip says why");
    other.chatDock->setFloating(false);
    QTRY_VERIFY2(!lockOf(other)->toolTip().contains(QStringLiteral("floating chat")), "docked again, the reason goes");
  }

  void aPinnedChatBesideThePanelHoldsItAndNeverRevealsIt() {
    MainWindow win(nullptr, false);
    if (!enter(win, Qt::RightDockWidgetArea)) QSKIP("the pointer cannot be warped here");
    const QRect chat(win.chatDock->mapTo(&win, QPoint(0, 0)), win.chatDock->size());
    pointAt(win, chat.center());
    QVERIFY2(!win.parts.fullscreen.state.panelShown, "the pointer on the chat alone reveals nothing");
    const int canvasRight = win.scroll->mapTo(&win, QPoint(0, 0)).x() + win.scroll->width();
    pointAt(win, QPoint(canvasRight - 4, win.height() / 2));
    QVERIFY2(win.parts.fullscreen.state.panelShown, "the 10px band at the canvas's edge, beside the chat, reveals the panel");
    QTest::qWait(600);
    const QRect chatNow(win.chatDock->mapTo(&win, QPoint(0, 0)), win.chatDock->size());
    pointAt(win, chatNow.center());
    QVERIFY2(win.parts.fullscreen.state.panelShown, "the pointer on the chat beside it holds the panel up");
    pointAt(win, QPoint(40, win.height() / 2));
    QVERIFY2(!win.parts.fullscreen.state.panelShown, "off both, it goes");
  }

  void anUnpinnedChatComesInFromItsEdgeAndStaysOpen() {
    MainWindow win(nullptr, false);
    if (!enter(win, Qt::LeftDockWidgetArea)) QSKIP("the pointer cannot be warped here");
    lockOf(win)->click();
    QVERIFY(!lockOf(win)->property("pinned").toBool());
    pointAt(win, QPoint(win.width() / 2, win.height() / 2));
    QTRY_VERIFY2(win.parts.fullscreen.state.chat->isAway() && !win.chatDock->isVisible(), "unpinned, the chat leaves the canvas");
    QVERIFY2(win.acts.chat->isChecked(), "away, it is still open");
    pointAt(win, QPoint(3, win.height() / 2));
    QTRY_VERIFY2(win.chatDock->isVisible() && !win.parts.fullscreen.state.chat->isAway(), "the left edge's band brings it in");
    lockOf(win)->click();
    QVERIFY2(win.chatDock->isVisible(), "pinned again, it stays");
  }

  // One block: the band brings the chat and the panel in the same pass, and the pointer leaving both takes them
  // together (the flight itself, Sliding's or the dust's, is off on this platform; ChatFullscreenFlight.cpp).
  void anUnpinnedChatAndItsPanelMoveAsOne() {
    MainWindow win(nullptr, false);
    if (!enter(win, Qt::RightDockWidgetArea)) QSKIP("the pointer cannot be warped here");
    lockOf(win)->click();
    pointAt(win, QPoint(40, win.height() / 2));
    QTRY_VERIFY(win.parts.fullscreen.state.chat->isAway() && !win.chatDock->isVisible());
    QCursor::setPos(win.mapToGlobal(QPoint(win.width() - 3, win.height() / 2)));
    win.parts.fullscreen.fsHoverTick();
    QVERIFY2(win.chatDock->isVisible() && win.selPanel->isVisible() && win.parts.fullscreen.state.panelShown,
             "the right edge brings the chat and the panel in one pass");
    QTest::qWait(300);
    pointAt(win, QPoint(40, win.height() / 2));
    QVERIFY2(!win.chatDock->isVisible() && !win.selPanel->isVisible(), "and they leave as one");
    QVERIFY(win.acts.chat->isChecked());
  }

  void anUnpinnedChatOnTopComesWithTheRows() {
    MainWindow win(nullptr, false);
    if (!enter(win, Qt::TopDockWidgetArea)) QSKIP("the pointer cannot be warped here");
    lockOf(win)->click();
    pointAt(win, QPoint(win.width() / 2, win.height() - 40));
    QTRY_VERIFY(win.parts.fullscreen.state.chat->isAway());
    QCursor::setPos(win.mapToGlobal(QPoint(win.width() / 2, 3)));
    win.parts.fullscreen.fsHoverTick();
    QVERIFY2(win.chatDock->isVisible() && win.parts.fullscreen.state.barsShown, "the top edge brings the chat and the rows together");
    const int chatFoot = win.chatDock->mapTo(&win, QPoint(0, win.chatDock->height())).y();
    QToolBar* row = win.parts.fullscreen.state.bars.isEmpty() ? nullptr : win.parts.fullscreen.state.bars.first();
    QVERIFY(row && row->isVisible());
    QVERIFY2(row->mapTo(&win, QPoint(0, 0)).y() >= chatFoot, "the rows stand below the chat");
  }

  // With motion on: entering with an unpinned top chat, the chat is away before the glide measures where the
  // canvas lands, so nothing moves under it after (a chat still sliding out moved the canvas, which then jumped).
  void enteringWithAnUnpinnedChatLandsTheCanvasAtOnce() {
    const auto motion = withMotion();
    MainWindow win(nullptr, false);
    if (!enter(win, Qt::TopDockWidgetArea)) QSKIP("the pointer cannot be warped here");
    lockOf(win)->click();
    pointAt(win, QPoint(win.width() / 2, win.height() - 40));
    win.parts.fullscreen.toggleFullscreenKind(true);   // out
    QTest::qWait(900);
    QCursor::setPos(win.mapToGlobal(QPoint(win.width() / 2, win.height() - 40)));
    win.parts.fullscreen.toggleFullscreenKind(true);   // and in again, unpinned
    const QRect landed(win.scroll->mapTo(&win, QPoint(0, 0)), win.scroll->size());
    QTest::qWait(1200);
    const QRect settled(win.scroll->mapTo(&win, QPoint(0, 0)), win.scroll->size());
    QCOMPARE(landed, settled);
    QVERIFY(win.parts.fullscreen.state.chat->isAway());
  }

  // Visuals ▸ Reveal panels at the edges, off: no edge brings anything in, the lock is gone, and an unpinned chat
  // comes back to stay until it is closed.
  void edgeRevealsOffKeepEverythingStill() {
    MainWindow win(nullptr, false);
    if (!enter(win, Qt::RightDockWidgetArea)) QSKIP("the pointer cannot be warped here");
    lockOf(win)->click();
    pointAt(win, QPoint(40, win.height() / 2));
    QTRY_VERIFY(win.parts.fullscreen.state.chat->isAway());
    stencil::gui::Settings s = win.settings;
    s.fsEdgeReveal = false;
    win.applySettings(s, false);
    QTRY_VERIFY2(!win.parts.fullscreen.state.chat->isAway() && win.chatDock->isVisible(), "the chat comes back, and stays");
    QVERIFY2(lockOf(win)->isHidden(), "no lock while the edges reveal nothing");
    pointAt(win, QPoint(win.width() / 2, 3));
    pointAt(win, QPoint(win.width() - 3, win.height() / 2));
    QVERIFY2(!win.parts.fullscreen.state.barsShown && !win.parts.fullscreen.state.panelShown, "neither edge brings anything in");
    s.fsEdgeReveal = true;
    win.applySettings(s, false);
    QVERIFY(!lockOf(win)->isHidden());
  }

  // Away, the chat is out of reach (hidden, so nothing focuses or tabs into it); its shortcut brings it in and
  // focuses the composer rather than closing it unseen, and going away again lets the focus go at once.
  // Browser twin: browser/tests/ui/fullscreen/chatInert.test.js.
  void theChatShortcutBringsAnAwayChatInAndFocusesTheComposer() {
    MainWindow win(nullptr, false);
    if (!enter(win, Qt::LeftDockWidgetArea)) QSKIP("the pointer cannot be warped here");
    lockOf(win)->click();
    pointAt(win, QPoint(win.width() / 2, win.height() / 2));
    QTRY_VERIFY(win.parts.fullscreen.state.chat->isAway() && !win.chatDock->isVisible());
    QShortcutEvent press(win.acts.chat->shortcut());
    QCoreApplication::sendEvent(win.acts.chat, &press);
    QVERIFY2(win.acts.chat->isChecked(), "the press did not close the open chat");
    QTRY_VERIFY2(win.chatDock->isVisible() && !win.parts.fullscreen.state.chat->isAway(), "it came in from its edge");
    QVERIFY2(win.chatDock->isAncestorOf(win.focusWidget()), "and the composer has the focus");
    pointAt(win, QPoint(win.width() / 2, win.height() / 2));
    QVERIFY2(!win.parts.fullscreen.state.chat->isAway(), "it stays until the pointer has been on it");
    const QRect chat(win.chatDock->mapTo(&win, QPoint(0, 0)), win.chatDock->size());
    pointAt(win, chat.center());
    lockOf(win)->setFocus();   // off the composer, which would keep it, but still inside the chat
    pointAt(win, QPoint(win.width() / 2, win.height() / 2));
    QTRY_VERIFY(win.parts.fullscreen.state.chat->isAway());
    QVERIFY2(!win.chatDock->isAncestorOf(QApplication::focusWidget()), "away again, nothing in it holds the focus");
  }

  // Typing, the chat stays though the pointer leaves it; once the composer lets the focus go it slides away by the
  // ordinary rule, with no pointer move needed. Browser twin: browser/tests/ui/fullscreen/chatInert.test.js.
  void aFocusedComposerKeepsAnUnpinnedChatUntilItsFocusLeaves() {
    MainWindow win(nullptr, false);
    if (!enter(win, Qt::LeftDockWidgetArea)) QSKIP("the pointer cannot be warped here");
    win.activateWindow();
    if (!QTest::qWaitForWindowActive(&win)) QSKIP("the window cannot take the focus here");
    lockOf(win)->click();
    pointAt(win, QPoint(3, win.height() / 2));
    QTRY_VERIFY(win.chatDock->isVisible() && !win.parts.fullscreen.state.chat->isAway());
    const QRect chat(win.chatDock->mapTo(&win, QPoint(0, 0)), win.chatDock->size());
    pointAt(win, chat.center());
    win.chatDock->focusInput();
    QTRY_VERIFY2(win.chatDock->isAncestorOf(QApplication::focusWidget()), "the composer has the focus");
    pointAt(win, QPoint(win.width() / 2, win.height() / 2));
    pointAt(win, QPoint(win.width() / 2 + 40, win.height() / 2));
    QVERIFY2(!win.parts.fullscreen.state.chat->isAway() && win.chatDock->isVisible(), "typing, the pointer leaving keeps it");
    win.setFocus();
    QTRY_VERIFY2(win.parts.fullscreen.state.chat->isAway(), "the focus gone from the composer, it slides away");
  }

};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.fullscreenChat.gui.moc"
