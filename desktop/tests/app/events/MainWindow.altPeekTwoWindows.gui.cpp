// MainWindow GUI e2e — two editor windows, one stacked over the other: an Alt press in the front
// window never peeks a popover of the window behind it, though every window filters app-wide and
// the pointer rests where the back window's icon lies under the front one.
#include "altPeekGui.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void anAltPressInTheFrontWindowLeavesTheBackOneAlone() {
    const auto motion = withMotion();
    MainWindow back(nullptr, /*restoreLast=*/false);
    bootForPeeks(back, MotionMode::NONE);
    if (!cursorWarps(back)) QSKIP("the platform ignores QCursor::setPos");
    back.move(back.pos() + QPoint(0, 400));   // room above it for the front window's toolbar
    QTRY_VERIFY(back.pos().y() >= 400);
    QWidget* icon = back.buttonForAction(back.acts.settings);
    QVERIFY2(icon && icon->isVisible(), "no visible Visuals button");
    const QPoint at = centreOf(icon);

    MainWindow front(nullptr, /*restoreLast=*/false);
    bootForPeeks(front, MotionMode::NONE);
    // The front window's canvas, not one of its icons, lies under the pointer.
    front.move(front.pos() + at - centreOf(front.canvas));
    QTRY_COMPARE(centreOf(front.canvas), at);
    front.raise();
    activate(front);
    QCursor::setPos(at);
    QTRY_COMPARE(QApplication::topLevelAt(at), static_cast<QWidget*>(&front));
    if (QWidget* fw = QApplication::focusWidget()) fw->clearFocus();

    bool backPeeked = false;
    QTimer watchdog;   // any popover is shut as it comes up, so nothing blocks the case
    QObject::connect(&watchdog, &QTimer::timeout, &front, [&] {
      backPeeked = backPeeked || bool(back.parts.popover.state.active);
      for (MainWindow* w : {&back, &front})
        if (w->parts.popover.state.active) w->parts.popover.state.active->done(QDialog::Rejected);
    });
    watchdog.start(100);
    QKeyEvent press(QEvent::KeyPress, Qt::Key_Alt, Qt::AltModifier);
    press.setTimestamp(1);
    QApplication::sendEvent(&front, &press);
    QKeyEvent release(QEvent::KeyRelease, Qt::Key_Alt, Qt::NoModifier);
    release.setTimestamp(2);
    QApplication::sendEvent(&front, &release);
    QTest::qWait(600);
    watchdog.stop();
    QVERIFY2(!backPeeked, "an Alt press in the front window peeked the back window's popover");
    QVERIFY(!back.parts.popover.state.active);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.altPeekTwoWindows.gui.moc"
