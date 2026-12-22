// MainWindow GUI e2e — In fullscreen, a window opened from a revealed tool row flies out of its icon,
// never down from above the screen while that icon is in plain sight.
// Shared ground (helpers, the loaded window, the motion pins) is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aRevealedFullscreenIconIsTheFlightOrigin() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QImage img(60, 40, QImage::Format_RGB32);
    img.fill(Qt::darkCyan);
    win.loadImageWithLayout(img, QJsonObject());
    settleLayout(&win, 150);
    win.parts.fullscreen.toggleFullscreen();
    settle([&] { return !win.parts.fullscreen.state.zoomAnim; }, 1500);
    QTest::qWait(qApp->platformName() == QLatin1String("offscreen") ? 0 : 1500);   // the native space switch
    win.parts.fullscreen.state.barsShown = true;
    win.parts.view.animateBarsHeight(win.parts.fullscreen.state.bars, true);
    settle([&] { return !win.parts.view.barsAnim; }, 2000);
    settleLayout(&win, 150);

    QAction* opener = nullptr;
    QWidget* icon = nullptr;
    for (QAction* a : {win.acts.projects, win.acts.crop, win.acts.info, win.acts.settings}) {
      QWidget* b = win.buttonForAction(a);
      if (b && b->isVisible() && b->height() > 4) { opener = a; icon = b; break; }
    }
    QVERIFY2(opener && icon, "no dialog icon on the revealed fullscreen rows");

    const auto motion = withMotion();
    RevealOriginWatcher watcher;
    qApp->installEventFilter(&watcher);
    const auto removeWatcher = qScopeGuard([&] { qApp->removeEventFilter(&watcher); });
    QString seen = "none";
    // The click may open the window a beat later (a press can still become a hold), so poll for it.
    QTimer closer;
    int upTicks = 0;
    connect(&closer, &QTimer::timeout, &win, [&] {
      QWidget* modal = QApplication::activeModalWidget();
      if (!modal || ++upTicks < 8) return;
      seen = modal->metaObject()->className();
      modal->close();
    });
    closer.start(20);
    const QPoint want = flightPointOf(icon, &win);
    QTest::mouseClick(icon, Qt::LeftButton);
    settle([&] { return watcher.captured && seen != "none"; }, 3000);
    closer.stop();
    QVERIFY2(watcher.captured, qPrintable("no flight played; the modal seen: " + seen));
    QVERIFY2((watcher.origin - want).manhattanLength() <= 2,
             qPrintable(QString("fullscreen: flight starts at %1, the revealed icon is at %2")
                            .arg(QDebug::toString(watcher.origin), QDebug::toString(want))));
    win.parts.fullscreen.toggleFullscreen();
  }

  // …and once the rows have folded away under the open window, the close rises into the top edge,
  // as an open with the rows away falls from it — never into the canvas centre (user report).
  void aCloseAfterTheRowsFoldRisesOffTheTop() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QImage img(60, 40, QImage::Format_RGB32);
    img.fill(Qt::darkCyan);
    win.loadImageWithLayout(img, QJsonObject());
    settleLayout(&win, 150);
    win.parts.fullscreen.toggleFullscreen();
    settle([&] { return !win.parts.fullscreen.state.zoomAnim; }, 1500);
    QTest::qWait(qApp->platformName() == QLatin1String("offscreen") ? 0 : 1500);
    win.parts.fullscreen.state.barsShown = true;
    win.parts.view.animateBarsHeight(win.parts.fullscreen.state.bars, true);
    settle([&] { return !win.parts.view.barsAnim; }, 2000);
    settleLayout(&win, 150);
    QWidget* icon = win.buttonForAction(win.acts.projects);
    QVERIFY2(icon && icon->isVisible(), "the Projects icon is not on the revealed rows");

    const auto motion = withMotion();
    RevealOriginWatcher watcher;
    qApp->installEventFilter(&watcher);
    const auto removeWatcher = qScopeGuard([&] { qApp->removeEventFilter(&watcher); });
    QString seen = "none";
    QTimer closer;
    int upTicks = 0;
    connect(&closer, &QTimer::timeout, &win, [&] {
      QWidget* modal = QApplication::activeModalWidget();
      if (!modal || ++upTicks < 8) return;
      if (upTicks == 8) {   // the window is up: the rows fold away under it, as the pointer leaving them does
        win.parts.fullscreen.state.barsShown = false;
        win.parts.view.animateBarsHeight(win.parts.fullscreen.state.bars, false);
        return;
      }
      if (win.parts.view.barsAnim || upTicks < 40) return;
      seen = modal->metaObject()->className();
      watcher.reset();
      QTest::keyClick(modal, Qt::Key_Escape);   // the user's way out; fullscreen must stay
      closer.stop();
    });
    closer.start(20);
    QTest::mouseClick(icon, Qt::LeftButton);
    settle([&] { return watcher.captured && seen != "none"; }, 4000);
    QVERIFY2(watcher.captured, qPrintable("no close flight played; the modal seen: " + seen));
    QVERIFY2(win.parts.fullscreen.state.active, "Escape on the window also left fullscreen");
    QVERIFY2(!icon->isVisible() || icon->height() < 4, "the rows never folded away");
    QVERIFY2(watcher.origin.y() >= 0 && watcher.origin.y() <= 2,
             qPrintable(QString("fullscreen close lands at %1, not on the window's top edge")
                            .arg(QDebug::toString(watcher.origin))));
    settle([&] { return !QApplication::activeModalWidget(); }, 1000);
    QTest::keyClick(&win, Qt::Key_Escape);   // with no window up, Escape is the mode's again
    QVERIFY2(!win.parts.fullscreen.state.active, "Escape on the editor no longer leaves fullscreen");
  }

  // A window opened from the revealed rows takes the pointer's moves: on the first one over it the
  // rows fold away, as the browser's strip does under its modal overlay (user report).
  void theRowsFoldOnceThePointerMovesOntoAnOpenWindow() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.parts.fullscreen.toggleFullscreen();
    QTest::qWait(qApp->platformName() == QLatin1String("offscreen") ? 0 : 1500);
    win.parts.fullscreen.state.barsShown = true;
    win.parts.view.animateBarsHeight(win.parts.fullscreen.state.bars, true);
    settle([&] { return !win.parts.view.barsAnim; }, 2000);
    QWidget* icon = win.buttonForAction(win.acts.projects);
    QVERIFY2(icon && icon->isVisible(), "the Projects icon is not on the revealed rows");

    bool folded = false, done = false;
    int ticks = 0;
    QTimer driver;
    connect(&driver, &QTimer::timeout, &win, [&] {
      QWidget* modal = QApplication::activeModalWidget();
      if (!modal) return;
      if (++ticks == 4) {
        const QPoint at = modal->rect().center();
        QCursor::setPos(modal->mapToGlobal(at));
        QMouseEvent move(QEvent::MouseMove, QPointF(at), QPointF(modal->mapToGlobal(at)),
                         Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(modal, &move);
        return;
      }
      if (ticks < 40) return;
      folded = !win.parts.fullscreen.state.barsShown;
      done = true;
      QTest::keyClick(modal, Qt::Key_Escape);
      driver.stop();
    });
    driver.start(20);
    QTest::mouseClick(icon, Qt::LeftButton);
    settle([&] { return done; }, 4000);
    QVERIFY2(done, "the window never opened");
    QVERIFY2(folded, "the rows stayed up under the open window");
    settle([&] { return !QApplication::activeModalWidget(); }, 1000);
    win.parts.fullscreen.toggleFullscreen();
  }
  // The system's own switch (the green button, ctrl-cmd-F) skips the toggle: left in the mode's state, a
  // normal window kept its tool rows hidden (user report). Both directions follow it.
  void theSystemsOwnFullscreenSwitchIsFollowed() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.showFullScreen();
    QTRY_VERIFY(win.parts.fullscreen.state.active);
    QTRY_VERIFY(!win.tools.headerToolbar->isVisible());
    win.showNormal();
    QTRY_VERIFY(!win.parts.fullscreen.state.active);
    QTRY_VERIFY(win.tools.headerToolbar->isVisible());
    // From the platform's side alone, as the green button comes: only its late, spontaneous word reaches the window.
    win.windowHandle()->setWindowStates(Qt::WindowFullScreen);
    QVERIFY(!win.parts.fullscreen.state.active);
    QTRY_VERIFY(win.parts.fullscreen.state.active && !win.parts.fullscreen.state.inWindow);
    QTRY_VERIFY(!win.tools.headerToolbar->isVisible());
    win.windowHandle()->setWindowStates(Qt::WindowNoState);
    QTRY_VERIFY(!win.parts.fullscreen.state.active);
    QTRY_VERIFY(win.tools.headerToolbar->isVisible());
    QVERIFY(!(win.windowState() & Qt::WindowFullScreen));
  }
  // The system taking the screen from the in-window kind is adopted, not left.
  void theSystemsScreenIsAdoptedFromTheInWindowKind() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.acts.fullscreenWindow->trigger();
    win.windowHandle()->setWindowStates(Qt::WindowFullScreen);
    QTRY_VERIFY(!win.parts.fullscreen.state.inWindow);
    QVERIFY(win.parts.fullscreen.state.active && !win.tools.headerToolbar->isVisible());
    win.parts.fullscreen.toggleFullscreen();
    QTRY_VERIFY(!(win.windowState() & Qt::WindowFullScreen));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.fullscreenFlight.gui.moc"
