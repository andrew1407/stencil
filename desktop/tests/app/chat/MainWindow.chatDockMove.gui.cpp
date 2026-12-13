// MainWindow GUI e2e — A docked chat moved to another edge under Sliding gives its old room back as the new one opens,
// one slide, never a snap (user report: edge to edge, the canvas jumped while only the picture poured).
// Shared ground (helpers, the loaded window, the motion pins) is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "../../steppedFrames.gui.hpp"
#include "motionPrefs.hpp"

#include <QDockWidget>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void movingTheDockedChatSlidesBothRooms() {
    const auto motion = withMotion();
    const auto mode = stencil::support::motionMode();
    const auto restoreMode = qScopeGuard([mode] { stencil::support::setMotionMode(mode); });
    stencil::support::setMotionMode(stencil::support::MotionMode::SLIDE);
    const SteppedFrames frames;   // a step is one frame of the slide, however loaded the machine
    MainWindow win(nullptr, false);
    win.resize(1300, 1000);   // room for the editor's least beside a full chat on every edge, or the window grows
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    using A = Qt::DockWidgetArea;
    const QVector<QPair<A, A>> moves{{Qt::LeftDockWidgetArea, Qt::RightDockWidgetArea},
                                     {Qt::RightDockWidgetArea, Qt::BottomDockWidgetArea},
                                     {Qt::BottomDockWidgetArea, Qt::TopDockWidgetArea},
                                     {Qt::TopDockWidgetArea, Qt::LeftDockWidgetArea}};
    for (const auto& [from, to] : moves) {
      win.addDockWidget(from, win.chatDock, Qt::Vertical);
      win.chatDock->setFloating(false);
      win.acts.chat->setChecked(true);
      win.parts.chatDockHost.setChatShown(true, false);
      QTRY_VERIFY(win.chatDock->isVisible() && win.dockWidgetArea(win.chatDock) == from);
      awaitAnim(win.parts.chatDockHost.chatAnim, 20000);
      awaitFlights(&win, 20000);
      settleLayout(&win, 40);
      // The canvas area in the window: every edge of it moves by steps, the first frame where it stood.
      const auto box = [&win] { return QRect(win.scroll->mapTo(&win, QPoint(0, 0)), win.scroll->size()); };
      QVector<QRect> seen{box()};
      win.parts.chatDockHost.pourChatMove(to, [&win, area = to] { win.addDockWidget(area, win.chatDock, Qt::Vertical); });
      const QString what = QStringLiteral("%1 → %2: ").arg(int(from)).arg(int(to));
      const auto str = [](const QRect& r) { return QStringLiteral("%1,%2 %3x%4").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height()); };
      QVERIFY2(box() == seen.first(), qPrintable(what + "the canvas jumped as the move began: " + str(seen.first()) + " → " + str(box())));
      {
        const auto sampler = SteppedFrames::eachFrame([&] { if (box() != seen.last()) seen << box(); });
        QVERIFY2(QTest::qWaitFor([&win] { return !win.parts.chatDockHost.chatAnim; }, 20000), qPrintable(what + "the slide never ended"));
      }
      awaitFlights(&win, 20000);
      settleLayout(&win, 40);
      if (box() != seen.last()) seen << box();
      int step = 0, travel = 0;
      for (int i = 1; i < seen.size(); ++i) {
        const QRect a = seen[i - 1], b = seen[i];
        step = std::max({step, std::abs(a.left() - b.left()), std::abs(a.top() - b.top()),
                         std::abs(a.right() - b.right()), std::abs(a.bottom() - b.bottom())});
      }
      const QRect s = seen.first(), e = seen.last();
      travel = std::max({std::abs(s.left() - e.left()), std::abs(s.top() - e.top()), std::abs(s.right() - e.right()),
                         std::abs(s.bottom() - e.bottom())});
      QVERIFY2(win.dockWidgetArea(win.chatDock) == to, qPrintable(what + "it never took the new edge"));
      QVERIFY2(travel > 150, qPrintable(what + QStringLiteral("the editor only moved %1 px").arg(travel)));
      QVERIFY2(seen.size() >= 6 && step <= travel / 3,
               qPrintable(what + QStringLiteral("%1 steps, the largest %2 of %3 px").arg(seen.size() - 1).arg(step).arg(travel)));
      QVERIFY2(!win.findChild<QDockWidget*>(QStringLiteral("chatMoveRoom")), qPrintable(what + "the old room's stand-in outlived the move"));
    }
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.chatDockMove.gui.moc"
