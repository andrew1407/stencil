// MainWindow GUI e2e — the slide flight: a window's photograph magnifying out of its anchor and
// back, quick both ways, and never clipped by the editor; a genie whose ghost is taken away never lands.
// Shared ground is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "../../../src/support/genie/GenieGhost.hpp"
#include "../../steppedFrames.gui.hpp"


class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // Slide flies the window's photograph: it MAGNIFIES out of its anchor on an ease-out and is
  // up by the browser's time over 1.5; the close is as quick and lands easing out too.
  // Transition (Sliding's picture flight is the genie, which needs a real screen): the window grows out of
  // its icon, solid while still small, so it is seen growing rather than first appearing already large.
  void transitionMagnifiesTheWindowQuicklyBothWays() {
    const auto motion = withMotion();
    const SteppedFrames frames;   // a sample is a frame and a ms is the flight's own, however loaded the machine
    using stencil::support::FramePulse;
    MainWindow win(nullptr, false);
    win.resize(1000, 700);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    stencil::support::setMotionMode(stencil::support::MotionMode::TRANSITION);
    QDialog dlg(&win);
    dlg.resize(300, 200);
    const QRect anchor(win.mapToGlobal(QPoint(40, 40)), QSize(26, 26));
    stencil::support::revealDialog(dlg, nullptr, anchor);
    QVector<QSize> sizes;
    QVector<double> alphas;
    // The ghost stands still over the whole path; its picture is painted at the frame's box and opacity.
    const auto alphaOf = [](QLabel* g) { return g->property("flightOpacity").toDouble(); };
    const auto sizeOf = [](QLabel* g) { return g->property("flightRect").toRect().size(); };
    const qint64 start = FramePulse::now();
    qint64 opened = -1;
    {
      const auto sampler = SteppedFrames::eachFrame([&] {
        if (QLabel* g = modalGhost(&win); g && g->property("flightRect").isValid()) { sizes.push_back(sizeOf(g)); alphas.push_back(alphaOf(g)); }
        else if (!sizes.isEmpty() && opened < 0) opened = FramePulse::now() - start;
      });
      dlg.show();
      QVERIFY2(QTest::qWaitFor([&] { return opened >= 0; }, 20000), "the open flight never landed");
    }
    QVERIFY2(sizes.size() > 3, "the open flight played");
    QVERIFY2(sizes.first().width() < 150, "it starts small, at its anchor");
    for (int i = 1; i < sizes.size(); ++i) QVERIFY2(sizes[i].width() >= sizes[i - 1].width(), "it only grows");
    for (int i = 1; i < alphas.size(); ++i) QVERIFY2(alphas[i] >= alphas[i - 1] - 1e-9, "it never dims on the way");
    QVERIFY2(alphas[alphas.size() / 2] > 0.999, "solid by mid-flight: seen growing, not fading up once large");
    QVERIFY2(opened < 420, qPrintable(QStringLiteral("up in %1ms").arg(opened)));
    const qint64 closing = FramePulse::now();
    dlg.hide();
    QTRY_VERIFY2(modalGhost(&win), "the close flight played");
    QTRY_VERIFY_WITH_TIMEOUT(!modalGhost(&win), 20000);
    QVERIFY2(FramePulse::now() - closing < 480, qPrintable(QStringLiteral("gone in %1ms").arg(FramePulse::now() - closing)));
    stencil::support::setMotionMode(stencil::support::MotionMode::PARTICLES);
  }

  // A window standing past the editor's top edge flies whole: its ghost is a window of its own,
  // never a child the editor clips. Offscreen has no real desktop to escape into.
  // A toast dismissed mid-pour ends its entrance this way: the ghost goes, and its landing never runs.
  void aGenieFlightEndsWhenItsGhostIsDeleted() {
    QWidget host;
    host.resize(400, 300);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));
    QPixmap shot(80, 40);
    shot.fill(Qt::red);
    const QRect from(host.mapToGlobal(QPoint(100, 100)), QSize(80, 40));
    const QRect edge(host.mapToGlobal(QPoint(2, 110)), QSize(2, 20));
    int landed = 0;
    QPointer<QWidget> ghost;
    QVERIFY(stencil::support::genie::fly(&host, shot, from, edge, true, false, [&landed] { ++landed; }, 200, &ghost));
    QVERIFY(ghost);
    delete ghost.data();
    QVERIFY(stencil::support::genie::fly(&host, shot, from, edge, true, false, [&landed] { landed += 10; }, 200));
    QTRY_COMPARE(landed, 10);
    QTest::qWait(300);
    QCOMPARE(landed, 10);
  }

  // The rule the ghost below is placed by: past the host's edge it is a window on a real screen, a child
  // inside the host or on the offscreen platform, and a window under a floating surface everywhere.
  void theSlideGhostEscapesTheHostOnlyWhereItMust() {
    const QRect host(200, 300, 900, 600);
    const QRect inside(300, 400, 200, 200), pastTop(300, 150, 400, 500);
    using stencil::support::modalGhostIsWindow;
    QVERIFY2(!modalGhostIsWindow(host, inside, false, false), "a flight inside the host stays a child");
    QVERIFY2(modalGhostIsWindow(host, pastTop, false, false), "a flight past the host's edge is a window");
    QVERIFY2(!modalGhostIsWindow(host, pastTop, false, true), "…except on the offscreen platform");
    QVERIFY2(modalGhostIsWindow(host, inside, true, true), "under a floating surface it is a window everywhere");
  }

  // The real flight, on whatever platform runs it: the ghost is placed by the rule above.
  void aSlideGhostPastTheWindowEdgeIsNotClipped() {
    const auto motion = withMotion();
    MainWindow win(nullptr, false);
    win.setGeometry(200, 300, 900, 600);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    stencil::support::setMotionMode(stencil::support::MotionMode::SLIDE);
    QDialog dlg(&win);
    dlg.setGeometry(win.x() + 100, win.y() - 150, 400, 500);
    stencil::support::revealDialog(dlg, nullptr, QRect(win.mapToGlobal(QPoint(40, 40)), QSize(26, 26)));
    struct GhostShown : QObject {   // read on its Show: a loaded machine may land the flight before a poll looks
      int asWindow = -1;   // -1 = no ghost shown yet
      bool eventFilter(QObject* o, QEvent* e) override {
        if (asWindow < 0 && e->type() == QEvent::Show && o->objectName() == QLatin1String("stencilModalGhost"))
          asWindow = static_cast<QWidget*>(o)->isWindow();
        return false;
      }
    } shown;
    qApp->installEventFilter(&shown);
    dlg.show();
    QTRY_VERIFY2(shown.asWindow >= 0, "the open flight played");
    qApp->removeEventFilter(&shown);
    const bool offscreen = QGuiApplication::platformName() == QLatin1String("offscreen");
    QVERIFY2(bool(shown.asWindow) != offscreen, offscreen ? "offscreen keeps the ghost a child of the host"
                                                         : "a ghost reaching past the editor is a window, not a clipped child");
    dlg.hide();
    QTest::qWait(500);
    stencil::support::setMotionMode(stencil::support::MotionMode::PARTICLES);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.motionSlide.gui.moc"
