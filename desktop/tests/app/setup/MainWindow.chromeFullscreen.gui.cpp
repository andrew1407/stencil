// MainWindow GUI e2e — Fullscreen: the reveal, the zoom it preserves, and that it leaves nothing behind.
// Shared ground (helpers, the loaded window, the motion pins) is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "../../steppedFrames.gui.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // Fullscreen edge-hover: the top toolbars and the right points panel reveal WITH AN ANIMATION and
  // do so MONOTONICALLY (no oscillation = no flicker), then hide and fully restore on exit.
  void fullscreenRevealAnimatesSmoothly() {
    const auto motion = withMotion();   // `none` (the suite's default) reveals without a fold
    const SteppedFrames frames;   // a sample is one frame of the slide, however loaded the machine
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));

    auto maxBarHeight = [&win] {
      int m = 0;
      for (QToolBar* b : win.findChildren<QToolBar*>())
        if (b->isVisible()) m = std::max(m, b->height());
      return m;
    };
    auto anyBarVisible = [&win] { for (QToolBar* b : win.findChildren<QToolBar*>()) if (b->isVisible()) return true; return false; };
    // A size getter's value on every frame until `done` holds; capMs bounds a hang, never the motion.
    auto sample = [](auto getter, auto done, int capMs) {
      QList<int> s{getter()};
      const auto sampler = SteppedFrames::eachFrame([&] { s.append(getter()); });
      (void)QTest::qWaitFor(done, capMs);
      return s;
    };
    const auto barsDone = [&win](bool on) { return [&win, on] { return win.parts.fullscreen.state.barsShown == on && !win.parts.view.barsAnim; }; };
    auto hasIntermediate = [](const QList<int>& s, int full) {   // some value strictly inside (0, full)
      for (int v : s) if (v > 2 && v < full - 2) return true;
      return false;
    };
    auto nonDecreasing = [](const QList<int>& s) {
      for (int i = 1; i < s.size(); ++i) if (s[i] < s[i - 1] - 1) return false;   // 1px slack
      return true;
    };
    auto nonIncreasing = [](const QList<int>& s) {
      for (int i = 1; i < s.size(); ++i) if (s[i] > s[i - 1] + 1) return false;
      return true;
    };

    QAction* fs = actionByText(&win, "Full Screen");
    QVERIFY(fs);
    // Mid-canvas first: off macOS the top band starts at the very edge, where a pointer may rest.
    QCursor::setPos(win.mapToGlobal(QPoint(win.width() / 2, win.height() / 2)));
    StateEchoes echoes;
    win.windowHandle()->installEventFilter(&echoes);
    fs->trigger();                                   // ENTER fullscreen (bars + panel hidden)
    QTRY_VERIFY_WITH_TIMEOUT(!anyBarVisible() && echoes.n >= 1, 10000);   // the platform's late resize lands before any sample

    // --- Top toolbars: cursor to the top band → animated slide-in ---
    QCursor::setPos(win.mapToGlobal(QPoint(win.width() / 2, stencil::gui::FullscreenController::REVEAL_TOP + 4)));
    const QList<int> up = sample(maxBarHeight, barsDone(true), 10000);
    QVERIFY2(barsDone(true)(), "the toolbar reveal never ended");
    const int full = maxBarHeight();
    QVERIFY2(full > 10, "toolbars should have revealed to a real height");
    QVERIFY2(hasIntermediate(up, full), "toolbar reveal popped instantly (no intermediate heights)");
    QVERIFY2(nonDecreasing(up), "toolbar reveal height oscillated (flicker)");

    // Cursor well below the keep-zone → animated slide-out.
    QCursor::setPos(win.mapToGlobal(QPoint(win.width() / 2, win.height() - 40)));
    const QList<int> down = sample(maxBarHeight, barsDone(false), 10000);
    QVERIFY2(nonIncreasing(down), "toolbar hide height oscillated (flicker)");
    QTest::qWait(120);

    // --- Right points panel: cursor to the right edge → animated slide-in reveal ---
    QWidget* panel = nullptr;
    for (QWidget* dw : win.findChildren<QWidget*>())
      if (QString(dw->metaObject()->className()).contains("SelectionPanel")) { panel = dw; break; }
    if (panel) {
      QCursor::setPos(win.mapToGlobal(QPoint(win.width() - 2, win.height() / 2)));
      auto panelW = [panel] { return panel->isVisible() ? panel->width() : 0; };
      const QList<int> pin = sample(panelW, [&win] { return win.parts.fullscreen.state.panelShown && !win.panelSlide.anim; }, 3000);
      const int pfull = pin.last();
      if (pfull > 10) {   // reveal fired (setPos is a soft no-op on some offscreen builds)
        QVERIFY2(hasIntermediate(pin, pfull), "panel reveal popped instantly (no intermediate widths)");
        QVERIFY2(nonDecreasing(pin), "panel reveal width oscillated (flicker)");
      } else {
        qWarning("panel reveal did not fire (cursor setPos likely a no-op offscreen)");
      }
    }

    // --- Exit: everything restored, no lingering graphics effect ---
    fs->trigger();
    QTRY_VERIFY(win.isVisible() && anyBarVisible() && !win.parts.view.barsAnim);
    for (QToolBar* b : win.findChildren<QToolBar*>()) QVERIFY(b->graphicsEffect() == nullptr);
  }

  // Entering and leaving fullscreen stretches the canvas out of its old viewport box — the desktop
  // twin of the FLIP in browser surface/motion.js. The ramp only ever ENDS on the zoom the user picked.
  void fullscreenStretchPreservesZoom() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    CanvasWidget* canvas = openLoaded(win);
    QVERIFY(canvas);
    QTRY_VERIFY_WITH_TIMEOUT(canvas->hasImage(), 5000);
    QVERIFY(QTest::qWaitForWindowExposed(&win));

    win.setZoom(0.5);
    const double chosen = canvas->getScale();
    QCOMPARE(chosen, 0.5);

    QAction* fs = actionByText(&win, "Full Screen");
    QVERIFY(fs);
    fs->trigger();
    // Outlast the ramp itself plus the bounded wait for the window manager's resize.
    QTRY_VERIFY_WITH_TIMEOUT(!win.parts.fullscreen.state.zoomAnim, 10000);
    QCOMPARE(canvas->getScale(), chosen);  // entering never changed the user's zoom

    fs->trigger();
    QTRY_VERIFY_WITH_TIMEOUT(!win.parts.fullscreen.state.zoomAnim, 10000);
    QCOMPARE(canvas->getScale(), chosen);  // …and neither did leaving
  }

  // Fullscreen pulls every toolbar out from under whatever they had in the air, and takes the logo's
  // own overlay with it: nothing may be left flying over the bare canvas.
  void fullscreenLeavesNothingBehindIt() {
    if (qApp->platformName() != QLatin1String("offscreen"))
      QSKIP("fullscreen gestures need the offscreen platform");
    const auto motion = withMotion();
    MainWindow win(nullptr, false);
    win.resize(1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    openLoaded(win);
    settle([&] { return win.canvas->hasImage(); }, 500);
    QVERIFY(win.tools.logoBtn);
    QWidget* fx = win.tools.logoFx;
    QVERIFY(fx);
    // The mark is up (the overlay paints the logo, blanked on the button itself).
    QTRY_VERIFY_WITH_TIMEOUT(fx->isVisible(), 2000);

    // Something is in the air when the switch happens — a control's own cloud.
    stencil::gui::DisintegrateOverlay::over(win.tools.logoBtn, &win,
                                           stencil::gui::DisintegrateOverlay::Sweep::FALL);
    const auto cloudsUp = [&win] {
      int n = 0;
      for (const char* name : {stencil::gui::DisintegrateOverlay::OBJECT_NAME,
                               "stencilControlReveal", "stencilFilterDust"})
        for (QWidget* w : win.findChildren<QWidget*>(QString::fromLatin1(name)))
          if (w->isVisible()) ++n;
      return n;
    };
    QVERIFY2(cloudsUp() > 0, "the test's own cloud never started");
    win.parts.fullscreen.toggleFullscreen();
    QTRY_VERIFY2(cloudsUp() == 0, "a cloud was left flying over the fullscreen canvas");
    QVERIFY2(!win.tools.logoBtn->isVisible(), "fullscreen kept the header row");
    QVERIFY2(!fx->isVisible(), "the logo's mark stayed up with its button gone");
    win.parts.fullscreen.toggleFullscreen();   // …and back, with the header row and its mark restored
    QTRY_VERIFY_WITH_TIMEOUT(win.tools.logoBtn->isVisible(), 2000);
    QTRY_VERIFY_WITH_TIMEOUT(fx->isVisible(), 2000);
    beat();
  }

  // A hide that lands mid-slide must not take the half-open width as the one to come back to: an
  // edge swipe in fullscreen used to shrink the panel a step per pass, down to its minimum.
  void interruptedPanelRevealKeepsItsWidth() {
    const auto motion = withMotion();
    const SteppedFrames frames;   // mid-slide stays mid-slide between two looks, however loaded the machine
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 900);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QTRY_VERIFY(win.selPanel->width() > 300);   // the deferred resizeDocks to the default width
    const int settledWidth = win.selPanel->width();
    win.parts.fullscreen.toggleFullscreen();
    QTRY_VERIFY_WITH_TIMEOUT(!win.parts.fullscreen.state.zoomAnim, 10000);
    win.setPanelShown(true, true);
    QTRY_VERIFY(win.selPanel->width() > 60);
    QVERIFY2(win.panelSlide.anim, "the reveal should still be sliding");
    win.setPanelShown(false, true);
    QTRY_VERIFY_WITH_TIMEOUT(!win.panelSlide.anim, 10000);
    QCOMPARE(win.panelSlide.restoreWidth, settledWidth);
    win.setPanelShown(true, true);
    QTRY_VERIFY_WITH_TIMEOUT(!win.panelSlide.anim, 10000);
    QCOMPARE(win.selPanel->width(), settledWidth);
    win.parts.fullscreen.toggleFullscreen();
    QTRY_COMPARE_WITH_TIMEOUT(win.selPanel->width(), settledWidth, 10000);
  }

  // The separator grip is the fullscreen panel's resize affordance too (browser #fs-panel-resizer), and it lands
  // with the panel: away through the slide, up once it settles.
  void fullscreenPanelKeepsItsGrip() {
    const auto motion = withMotion();
    const SteppedFrames frames;
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 900);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QVERIFY(win.parts.dockChrome.panelGrip);
    win.parts.fullscreen.toggleFullscreen();
    QTRY_VERIFY_WITH_TIMEOUT(!win.parts.fullscreen.state.zoomAnim, 10000);
    QVERIFY(!win.parts.dockChrome.panelGrip->isVisible());
    win.setPanelShown(true, true);
    QTRY_VERIFY(win.selPanel->width() > 60);
    QVERIFY2(win.panelSlide.anim && !win.parts.dockChrome.panelGrip->isVisible(), "the grip ran ahead of the sliding panel");
    QTRY_VERIFY_WITH_TIMEOUT(!win.panelSlide.anim, 10000);
    QTRY_VERIFY2(win.parts.dockChrome.panelGrip->isVisible(), "no grip on the revealed fullscreen panel");
    QVERIFY(win.selPanel->maximumWidth() > win.selPanel->minimumWidth());   // …and it can still be dragged
    win.parts.fullscreen.toggleFullscreen();
    QTRY_VERIFY_WITH_TIMEOUT(!win.parts.fullscreen.state.active && !win.panelSlide.anim, 10000);
    QTRY_VERIFY(win.parts.dockChrome.panelGrip->isVisible());
  }

  // The canvas meets the window's edges (browser fullscreen.css inset 0): no gutter of its own ground, and
  // the right band reaches the edge a flung pointer lands on; leaving gives the gutters back.
  void fullscreenCanvasFillsTheWindow() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.acts.fullscreen->trigger();
    QTRY_COMPARE(win.scroll->mapTo(&win, QPoint(win.scroll->width(), 0)).x(), win.width());
    QCOMPARE(win.centralLayout->contentsMargins(), QMargins()); QCOMPARE(win.scroll->frameWidth(), 0);
    win.acts.fullscreen->trigger();
    QTRY_VERIFY(win.centralLayout->contentsMargins().bottom() > 0);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.chromeFullscreen.gui.moc"
