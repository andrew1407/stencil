// MainWindow GUI e2e — The logo stage: the hold that opens it, the lock it puts on the editor,
// and the pink show's edit. Shared ground (helpers, the loaded window) is in MainWindow.gui.hpp.
#include "../../MainWindowSkin.gui.hpp"
#include "LogoStage.hpp"
#include "logoStageRules.hpp"

using stencil::gui::LogoStage;
namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  // The hold is seconds long in the table; a test shrinks its timer the way the menu suites do.
  static void holdLogo(MainWindow& win, LogoStage* stage) {
    auto* hold = stage->findChild<QTimer*>("logoHold");
    QVERIFY(hold);
    QToolButton* logo = win.tools.logoBtn;
    const QPoint c = logo->rect().center();
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(c), logo->mapToGlobal(c),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(logo, &press);
    QVERIFY(hold->isActive());
    hold->setInterval(1);
    QTest::qWait(40);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }


  // Violet is the neon show's accent, so a hold opens it — and the accent must NOT cycle.
  void holdingTheMarkOpensItsShowWithoutCyclingTheAccent() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(900, 700);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.settings.accentColor = "violet";
    LogoStage* stage = stageOf(win);
    QVERIFY2(stage, "the stage is not installed");
    QCOMPARE(stage->isOpen(), false);
    QCOMPARE(stage->heldShow(), QString("neonOn"));

    holdLogo(win, stage);
    QVERIFY2(stage->isOpen(), "a long hold opens the show");
    QCOMPARE(stage->showName(), QString("neonOn"));
    QVERIFY2(stage->isVisible(), "…and it covers the window");
    QCOMPARE(stage->size(), win.rect().size());

    // The release after a hold is consumed, so the 250ms accent cycle never arms.
    QToolButton* logo = win.tools.logoBtn;
    const QPoint c = logo->rect().center();
    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(c), logo->mapToGlobal(c),
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(logo, &release);
    QVERIFY2(!win.tools.logoClickTimer->isActive(), "the accent cycle must not follow a hold");
    QCOMPARE(win.settings.accentColor, QString("violet"));
  }

  // While it is up the editor hears nothing; Escape is the way out.
  void whileTheStageIsUpEveryKeyButEscapeIsSwallowed() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(900, 700);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.settings.accentColor = "violet";
    LogoStage* stage = stageOf(win);
    QVERIFY(stage->activateByName("neonOn"));

    QKeyEvent key(QEvent::KeyPress, Qt::Key_Z, Qt::NoModifier, "z");
    QVERIFY2(QApplication::sendEvent(&win, &key), "a plain key is taken by the stage");
    QVERIFY(stage->isOpen());
    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(&win, &esc);
    QVERIFY2(!stage->isOpen(), "Escape ends it");
  }

  // Nothing at all happens outside the bare window.
  void aModalOrFullscreenWindowOpensNoShow() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(900, 700);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.settings.accentColor = "violet";
    LogoStage* stage = stageOf(win);
    win.parts.fullscreen.state.active = true;
    QVERIFY2(!stage->activateByName("neonOn"), "fullscreen opens nothing");
    win.parts.fullscreen.state.active = false;
    QVERIFY(stage->activateByName("neonOn"));
    QVERIFY2(!stage->activateByName("neonOn"), "the show that is up is not restarted");
    QVERIFY2(stage->activateByName("makeSomeSunshine"), "another show replaces it");
    QCOMPARE(stage->showName(), QString("makeSomeSunshine"));
    stage->dismiss();
  }

  // A press away from the mark ends the show, as it does in the browser; and nothing of the
  // window's own chrome may sit on top of the stage while it is up. Through the window HANDLE,
  // where a real press lands before any widget sees it — sent to the stage it cannot catch the
  // lock swallowing it on the way.
  void aPressAwayFromTheMarkEndsItAndTheHeaderMarkIsCovered() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(900, 700);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.settings.accentColor = "violet";
    LogoStage* stage = stageOf(win);
    QVERIFY(stage->activateByName("neonOn"));
    QWidget* fx = win.findChild<QWidget*>("logoHoverFx");
    QVERIFY2(fx && !fx->isVisible(), "the header mark must not paint over the stage");
    // The dock edges re-raise themselves on every layout pass, so a RESIZE is what put them
    // back over the stage; they have to stay down through one.
    QWidget* grip = win.findChild<QWidget*>("panelGrip");
    QVERIFY(grip);
    QVERIFY2(!grip->isVisible(), "the panel grip must not paint over the stage");
    win.resize(1100, 820);
    QTest::qWait(80);
    QVERIFY2(!grip->isVisible(), "…and a resize must not raise it back over");

    // The mark is the one thing a press acts on, so it — and only it — wears the hand.
    const QPoint corner(12, win.height() - 12);   // far from the centred mark
    const auto hover = [&](QPoint p) {
      QMouseEvent mv(QEvent::MouseMove, QPointF(p), win.mapToGlobal(p), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
      QApplication::sendEvent(stage, &mv);
      return stage->cursor().shape();
    };
    QCOMPARE(hover(win.rect().center()), Qt::PointingHandCursor);
    QCOMPARE(hover(corner), Qt::ArrowCursor);
    QTest::mouseClick(win.windowHandle(), Qt::LeftButton, Qt::NoModifier, corner);
    QTRY_VERIFY2(!stage->isOpen(), "a press away from the mark ends the show");
    QTRY_VERIFY2(fx && fx->isVisible(), "…and the header mark comes back");
    QVERIFY2(grip->isVisible(), "…and so does the panel grip");
  }

  // A press EASES the light and the cloud in, and eases them back out — never a step.
  void aPressRampsTheIntensityInsteadOfSteppingIt() {
    const auto motion = withMotion();
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(900, 700);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.settings.accentColor = "violet";
    LogoStage* stage = stageOf(win);
    QVERIFY(stage->activateByName("neonOn"));
    const double full = support::logoStageConfig().holdBoost;
    QCOMPARE(stage->boostNow(), 1.0);

    const QPoint c = stage->rect().center();
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(c), win.mapToGlobal(c),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(stage, &press);
    QTRY_VERIFY(stage->boostNow() > 1.0);   // the first frame of the press
    const double early = stage->boostNow();
    QVERIFY2(early > 1.0 && early < full, "the press is part way in, not already there");
    QTRY_VERIFY2_WITH_TIMEOUT(stage->boostNow() > full * 0.9, "…and it arrives while held", 10000);

    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(c), win.mapToGlobal(c),
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    const double atRelease = stage->boostNow();
    QApplication::sendEvent(stage, &release);
    QTRY_VERIFY(stage->boostNow() < atRelease);   // the first frame after it
    const double falling = stage->boostNow();
    QVERIFY2(falling < full && falling > 1.0, "letting go eases back out, not off");
    QTRY_VERIFY2_WITH_TIMEOUT(stage->boostNow() < 1.05, "…all the way to rest", 10000);
    stage->dismiss();
  }

  // The blank the pink show makes is fitted before its dust measures it, so the cloud is the
  // page's size and not the viewport's.
  void thePinkShowsBlankAssemblesAtItsFittedSize() {
    const auto motion = withMotion();
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    LogoStage* stage = stageOf(win);
    QVERIFY(stage);
    QVERIFY(!win.canvas->hasImage());
    QVERIFY(stage->activateByName("pinkVibe"));
    QWidget* viewport = win.scroll->viewport();
    const auto clouds = viewport->findChildren<QWidget*>(
        QString::fromLatin1(stencil::gui::DisintegrateOverlay::OBJECT_NAME));
    QVERIFY2(!clouds.isEmpty(), "the blank assembles from dust");
    const QRect cloud = clouds.last()->geometry();
    QVERIFY2(win.canvas->width() < viewport->width(), "the page is fitted, narrower than the view");
    QCOMPARE(cloud.size(), win.canvas->size());
  }

  // The pink show is an edit: the tint, and the heart as one step on the user's own stack.
  void thePinkShowTintsThePageAndDrawsItsHeart() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    CanvasWidget* canvas = openLoaded(win);
    QVERIFY(canvas->hasImage());
    const int before = int(canvas->getLines().size());
    LogoStage* stage = stageOf(win);
    QVERIFY(stage->activateByName("pinkVibe"));
    QVERIFY2(!stage->isOpen(), "the pink show opens no stage");

    const support::LogoStageConfig& cfg = support::logoStageConfig();
    QCOMPARE(win.settings.imageFilter, QString("custom"));
    QCOMPARE(canvas->getFilterColor().name(), cfg.pinkTint.name());
    QCOMPARE(int(canvas->getLines().size()), before + 1);
    const stencil::core::Line& heart = canvas->getLines().back();
    QVERIFY2(heart.locked, "the heart is a closed shape");
    QCOMPARE(QString::fromStdString(heart.fillColor), cfg.heartFill);
    QCOMPARE(int(heart.points.size()), cfg.heartPoints);
    QVERIFY2(canvas->canUndo(), "…and it is one undoable step");
    // The heart IS the show: a page taller than the viewport would hide it, so the view fits.
    const QSize view = win.scroll->viewport()->size();
    const double scale = canvas->getScale();
    QVERIFY2(canvas->getImage().width() * scale <= view.width() + 1
                 && canvas->getImage().height() * scale <= view.height() + 1,
             "the whole page is in view when the show ends");
    win.acts.undo->trigger();   // the tint and the heart are one step
    QCOMPARE(int(canvas->getLines().size()), before);
    QCOMPARE(win.settings.imageFilter, QString("none"));
  }

};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.logoStage.gui.moc"
