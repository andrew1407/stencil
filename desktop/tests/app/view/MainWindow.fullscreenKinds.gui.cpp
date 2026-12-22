// MainWindow GUI e2e — The two fullscreens: Full Screen (Alt+F, a click) takes the screen, Fullscreen in
// Window (Alt+Shift+F, a double-click) hides the chrome inside the window as it is; right-click opens a
// menu of both (browser ui/fullscreen/button.js). Shared ground is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"

#include "uiTimings.hpp"

#include <QContextMenuEvent>
#include <QMenu>
#include <utility>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static QToolButton* fullscreenButton(MainWindow& win) {
    for (QToolButton* b : win.findChildren<QToolButton*>())
      if (b->defaultAction() == win.acts.fullscreen) return b;
    return nullptr;
  }
  // What the platform delivers for one button press-and-release; a double-click's second press is a DblClick.
  static void send(QWidget* w, QEvent::Type t) {
    const QPointF at(4, 4);
    QMouseEvent e(t, at, w->mapToGlobal(at), Qt::LeftButton,
                  t == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(w, &e);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void theHotkeysAreAltFAndAltShiftF() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QCOMPARE(win.acts.fullscreen->shortcut(), QKeySequence(QStringLiteral("Alt+F")));
    QCOMPARE(win.acts.fullscreenWindow->shortcut(), QKeySequence(QStringLiteral("Alt+Shift+F")));
    QCOMPARE(win.acts.flipImage->shortcut(), QKeySequence(QStringLiteral("Alt+Shift+H")));
    QVERIFY2(win.acts.fullscreen->toolTip().contains(QStringLiteral("Double-click")), "the tooltip names the double-click");
  }

  void inWindowKeepsTheWindowAndHidesTheChrome() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.acts.fullscreenWindow->trigger();
    QVERIFY(win.parts.fullscreen.state.active && win.parts.fullscreen.state.inWindow);
    QVERIFY(!win.tools.headerToolbar->isVisible());
    QTest::qWait(50);
    QVERIFY2(!(win.windowState() & Qt::WindowFullScreen), "in-window fullscreen must not take the screen");
    QCOMPARE(win.acts.fullscreenWindow->text(), QStringLiteral("Exit Fullscreen in Window"));
    win.acts.fullscreenWindow->trigger();
    QVERIFY(!win.parts.fullscreen.state.active);
    QVERIFY(win.tools.headerToolbar->isVisible());
  }

  void theOtherKindSwitchesWithoutLeaving() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.acts.fullscreenWindow->trigger();
    win.acts.fullscreen->trigger();
    QVERIFY(win.parts.fullscreen.state.active && !win.parts.fullscreen.state.inWindow);
    QVERIFY(!win.tools.headerToolbar->isVisible());
    QTRY_VERIFY(win.windowState() & Qt::WindowFullScreen);
    win.acts.fullscreenWindow->trigger();
    QVERIFY(win.parts.fullscreen.state.active && win.parts.fullscreen.state.inWindow);
    QTRY_VERIFY(!(win.windowState() & Qt::WindowFullScreen));
    QVERIFY2(win.parts.fullscreen.state.active, "the system's state change from our own switch is not an exit");
    win.parts.fullscreen.toggleFullscreen();   // the Escape path: off, whichever kind
    QVERIFY(!win.parts.fullscreen.state.active);
  }

  void clickIsTheScreenDoubleClickTheWindow() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QToolButton* btn = fullscreenButton(win);
    QVERIFY(btn);
    send(btn, QEvent::MouseButtonPress);
    send(btn, QEvent::MouseButtonRelease);
    QVERIFY2(!win.parts.fullscreen.state.active, "a click waits out the double-click interval");
    QTRY_VERIFY(win.parts.fullscreen.state.active);
    QVERIFY(!win.parts.fullscreen.state.inWindow);
    win.parts.fullscreen.toggleFullscreen();
    QVERIFY(!win.parts.fullscreen.state.active);
    QTRY_VERIFY(!(win.windowState() & Qt::WindowFullScreen));

    for (QEvent::Type t : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease, QEvent::MouseButtonDblClick,
                           QEvent::MouseButtonRelease})
      send(btn, t);
    QVERIFY(win.parts.fullscreen.state.active && win.parts.fullscreen.state.inWindow);
    QTest::qWait(stencil::support::uiTimings().doubleClickMs + 50);
    QVERIFY2(win.parts.fullscreen.state.active && win.parts.fullscreen.state.inWindow, "the double never also fires the single");
    win.parts.fullscreen.toggleFullscreen();
  }

  // The platform's word on a switch lands a loop turn or more after it: the entry's, landing after a quick exit,
  // is the app's own echo, never the system taking the screen.
  void aLateEchoOfTheAppsOwnSwitchIsNotFollowed() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    StateEchoes echoes;
    win.windowHandle()->installEventFilter(&echoes);
    win.parts.fullscreen.toggleFullscreen();
    win.parts.fullscreen.toggleFullscreen();
    QCOMPARE(echoes.n, 0);
    QTRY_VERIFY(echoes.n >= 2);
    bool turned = false;   // queued behind anything the echoes queued
    QTimer::singleShot(0, &win, [&turned] { turned = true; });
    QTRY_VERIFY(turned);
    QVERIFY2(!win.parts.fullscreen.state.active, "the entry's late echo re-entered fullscreen");
    QTRY_VERIFY(!(win.windowState() & Qt::WindowFullScreen));
    QVERIFY(win.tools.headerToolbar->isVisible());
  }

  // Back in between the two late echoes, where the first has left the window reading as fullscreen already.
  void aSwitchBetweenTheEchoesStillReachesTheScreen() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    struct Reenter : QObject {
      MainWindow* win = nullptr;
      bool done = false;
      bool eventFilter(QObject*, QEvent* e) override {
        if (e->type() != QEvent::WindowStateChange || !e->spontaneous() || std::exchange(done, true)) return false;
        win->parts.fullscreen.toggleFullscreen();
        return false;
      }
    } reenter;
    reenter.win = &win;
    win.installEventFilter(&reenter);
    StateEchoes echoes;
    win.windowHandle()->installEventFilter(&echoes);
    win.parts.fullscreen.toggleFullscreen();
    win.parts.fullscreen.toggleFullscreen();
    QTRY_VERIFY(reenter.done && echoes.n >= 2);   // both late echoes, the exit's last
    QVERIFY(win.parts.fullscreen.state.active && !win.parts.fullscreen.state.inWindow);
    QTRY_VERIFY2(win.windowHandle()->windowStates() & Qt::WindowFullScreen, "the mode is on the screen, the window not");
    QVERIFY(win.windowState() & Qt::WindowFullScreen);
    win.removeEventFilter(&reenter);
    win.parts.fullscreen.toggleFullscreen();
  }

  // A held press opens the menu; its release picks the row under it, or closes the menu anywhere else.
  void holdThenReleasePicksTheRowUnderIt() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QToolButton* btn = fullscreenButton(win);
    QVERIFY(btn);
    for (const bool onRow : {false, true}) {
      send(btn, QEvent::MouseButtonPress);
      QTest::qWait(stencil::support::uiTimings().longPressMs + 80);
      QMenu* menu = win.parts.fullscreen.fsMenu;
      QVERIFY(menu);
      QTRY_VERIFY(menu->isVisible());
      const QPointF at = onRow ? QPointF(menu->actionGeometry(menu->actions().at(1)).center()) : QPointF(-40, -40);
      QMouseEvent up(QEvent::MouseButtonRelease, at, menu->mapToGlobal(at), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
      QApplication::sendEvent(menu, &up);
      QTRY_VERIFY(!menu->isVisible());
      QTest::qWait(30);
      QTRY_COMPARE(win.parts.fullscreen.state.active, onRow);   // off the list: closed, nothing chosen
      if (onRow) QVERIFY(win.parts.fullscreen.state.inWindow);
      send(btn, QEvent::MouseButtonRelease);   // the button's own copy of the release is swallowed
      QTest::qWait(stencil::support::uiTimings().doubleClickMs + 50);
      QCOMPARE(win.parts.fullscreen.state.active, onRow);
    }
    win.parts.fullscreen.toggleFullscreen();
  }


  void rightClickOpensBothKinds() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QToolButton* btn = fullscreenButton(win);
    QVERIFY(btn);
    QContextMenuEvent ev(QContextMenuEvent::Mouse, QPoint(4, 4), btn->mapToGlobal(QPoint(4, 4)));
    QApplication::sendEvent(btn, &ev);
    QMenu* menu = win.parts.fullscreen.fsMenu;
    QVERIFY(menu);
    QTRY_VERIFY(menu->isVisible());
    const QList<QAction*> rows = menu->actions();
    QCOMPARE(rows.size(), 2);
    QVERIFY(rows[0]->text().startsWith(QStringLiteral("Full Screen")));
    QVERIFY(rows[1]->text().startsWith(QStringLiteral("Fullscreen in Window")));
    QVERIFY2(!rows[0]->icon().isNull() && !rows[1]->icon().isNull(), "each row carries its glyph");
    QVERIFY(!win.parts.fullscreen.state.active);
    rows[1]->trigger();
    menu->hide();
    QTRY_VERIFY(win.parts.fullscreen.state.active && win.parts.fullscreen.state.inWindow);
    win.parts.fullscreen.toggleFullscreen();
  }

  // In fullscreen the selected-line bar still comes and goes as it does docked: its space eases open from
  // nothing and shut again (browser fullscreen/selectionBar.js, where the overlay used to snap: user report).
  void theSelectedLineBarStillEasesInAndOutInFullscreen() {
    const auto motion = withMotion();
    MainWindow win(nullptr, false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    CanvasWidget* canvas = openLoaded(win);
    QTRY_VERIFY_WITH_TIMEOUT(canvas->hasImage(), 5000);
    stencil::core::Line line;
    line.points = {{20, 20}, {80, 80}};
    canvas->setLines({line});
    win.acts.fullscreenWindow->trigger();
    QVERIFY(win.parts.fullscreen.state.active);
    canvas->selectLineByIndex(0);
    QTRY_VERIFY_WITH_TIMEOUT(win.selectedLineDock->isVisible(), 2000);
    QVERIFY2(win.selectedLineDock->height() < 20, "its space opens from nothing");
    QTRY_COMPARE_WITH_TIMEOUT(win.selectedLineDock->maximumHeight(), win.selectedLineBar->height(), 2000);
    canvas->deselect();
    QVERIFY2(win.selectedLineDock->isVisible(), "it holds its space while it shuts");
    QTRY_VERIFY_WITH_TIMEOUT(!win.selectedLineDock->isVisible(), 2000);
    win.acts.fullscreenWindow->trigger();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.fullscreenKinds.gui.moc"
