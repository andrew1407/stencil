// MainWindow GUI e2e — A docked chat floated from its header gives its room back as a slide, from every edge and in
// every moving mode (user report: docked at the bottom, Float jumped the canvas to its new height at once).
// Shared ground (helpers, the loaded window, the motion pins) is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "../../steppedFrames.gui.hpp"
#include "motionPrefs.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // The editor shell's extent on the chat's axis, sampled on every frame of the float until the slide is done.
  static QVector<int> floatFrames(MainWindow& win, Qt::DockWidgetArea area) {
    const bool horiz = area == Qt::LeftDockWidgetArea || area == Qt::RightDockWidgetArea;
    const auto shell = [&win, horiz] { return horiz ? win.editor->width() : win.editor->height(); };
    QVector<int> seen{shell()};
    {
      const auto sampler = SteppedFrames::eachFrame([&] { if (shell() != seen.last()) seen << shell(); });
      emit static_cast<stencil::gui::ChatDock*>(win.chatDock)->floatToggleRequested();
      (void)QTest::qWaitFor([&win] { return !win.parts.chatDockHost.chatAnim && win.chatDock->isFloating(); }, 20000);
    }
    settleLayout(&win, 40);
    if (shell() != seen.last()) seen << shell();
    return seen;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void floatingADockedChatSlidesItsRoomBack() {
    const auto motion = withMotion();
    const SteppedFrames frames;   // a sample is one frame of the slide, however loaded the machine
    const auto mode = stencil::support::motionMode();
    const auto restoreMode = qScopeGuard([mode] { stencil::support::setMotionMode(mode); });
    MainWindow win(nullptr, false);
    win.resize(1200, 820);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QVERIFY(win.chatDock && win.editor);
    using stencil::support::MotionMode;
    const QVector<QPair<MotionMode, const char*>> modes{
        {MotionMode::PARTICLES, "particles"}, {MotionMode::SLIDE, "slide"}, {MotionMode::TRANSITION, "transition"}};
    const QVector<QPair<Qt::DockWidgetArea, const char*>> areas{
        {Qt::BottomDockWidgetArea, "bottom"}, {Qt::TopDockWidgetArea, "top"},
        {Qt::LeftDockWidgetArea, "left"}, {Qt::RightDockWidgetArea, "right"}};
    win.parts.chatDockHost.chatPlaced = true;   // each side below stands in for the user's own pick: no opening fit
    for (const auto& [m, modeName] : modes) {
      stencil::support::setMotionMode(m);
      for (const auto& [area, areaName] : areas) {
        win.addDockWidget(area, win.chatDock, Qt::Vertical);
        win.chatDock->setFloating(false);
        win.acts.chat->setChecked(true);
        win.parts.chatDockHost.setChatShown(true, false);
        QTRY_VERIFY(win.chatDock->isVisible() && !win.chatDock->isFloating());
        awaitAnim(win.parts.chatDockHost.chatAnim, 20000);
        QVERIFY(awaitFlights(&win, 20000));
        settleLayout(&win, 40);
        const QVector<int> seen = floatFrames(win, area);
        const int travel = seen.last() - seen.first();
        int step = 0;
        for (int i = 1; i < seen.size(); ++i) step = std::max(step, std::abs(seen[i] - seen[i - 1]));
        const QString what = QStringLiteral("%1, docked %2: ").arg(modeName, areaName);
        QVERIFY2(win.chatDock->isFloating(), qPrintable(what + "it never floated"));
        QVERIFY2(travel > 200, qPrintable(what + QStringLiteral("the shell only grew %1 px").arg(travel)));
        QVERIFY2(seen.size() >= 5 && step <= travel / 2,
                 qPrintable(what + QStringLiteral("the room came back in %1 steps, the largest %2 of %3 px")
                                        .arg(seen.size() - 1).arg(step).arg(travel)));
        qInfo("%s%s", qPrintable(what), qPrintable([&seen] { QStringList l; for (int v : seen) l << QString::number(v); return l.join(' '); }()));
        QVERIFY(awaitFlights(&win, 20000));
        QTest::qWait(400);   // the float's own reveal
      }
    }
  }

  // A floating chat opens on its transcript's end, the rows that came while it was shut included: what its flight
  // photographs is where it lands, and nothing scrolls once it has (user report: it flew in at the top, then jumped).
  void floatingChatOpensAtItsEnd() {
    const auto motion = withMotion();
    MainWindow win(nullptr, false);
    win.resize(1200, 820);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    auto* dock = win.chatDock;
    dock->setFloating(true);
    for (int i = 0; i < 40; ++i) dock->appendUser(QStringLiteral("message %1 with enough words to wrap a little").arg(i));
    QTest::qWait(50);
    QScrollBar* bar = dock->findChild<QScrollArea*>()->verticalScrollBar();
    QVector<int> seen;
    QObject::connect(bar, &QScrollBar::valueChanged, &win, [&seen](int v) { seen << v; });
    win.acts.chat->setChecked(true);
    const int atOpen = bar->value(), maxAtOpen = bar->maximum();
    QTRY_VERIFY(dock->isVisible());
    awaitFlights(&win);
    QTest::qWait(300);
    QVERIFY2(bar->maximum() > 0, "the transcript overflows");
    QTRY_VERIFY2(atOpen == maxAtOpen && atOpen == bar->value(),
             qPrintable(QStringLiteral("opened at %1 of %2, landed at %3 of %4").arg(atOpen).arg(maxAtOpen)
                            .arg(bar->value()).arg(bar->maximum())));
    for (const int v : seen)
      QVERIFY2(v == bar->value(), qPrintable(QStringLiteral("it scrolled through %1 on the way to %2").arg(v).arg(bar->value())));
  }

  // Reduced motion (the None mode) still floats it at once.
  void floatingWithoutMotionIsInstant() {
    const auto still = withoutMotion();
    MainWindow win(nullptr, false);
    win.resize(1200, 820);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.addDockWidget(Qt::BottomDockWidgetArea, win.chatDock, Qt::Vertical);
    win.chatDock->setFloating(false);
    win.acts.chat->setChecked(true);
    QTRY_VERIFY(win.chatDock->isVisible() && !win.chatDock->isFloating());
    emit static_cast<stencil::gui::ChatDock*>(win.chatDock)->floatToggleRequested();
    QVERIFY2(win.chatDock->isFloating() && !win.parts.chatDockHost.chatAnim, "no motion floats it in the same turn");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.chatDockFloat.gui.moc"
