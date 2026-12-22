// MainWindow GUI e2e — Fullscreen reveals against the picture and their own exits: a band hovered while a surface
// still leaves brings nothing back until it has gone, and the first reveal holds the picture where it is now.
// Browser twin: browser/tests/ui/fullscreen/panelExit.test.js. Shared ground is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "windowMotion.hpp"

#include <QComboBox>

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
    QTest::qWait(400);
    const QPoint mid = win.mapToGlobal(QPoint(win.width() / 2, win.height() / 2));
    QCursor::setPos(mid);
    if (QCursor::pos() != mid) return false;
    win.parts.fullscreen.toggleFullscreenKind(/*inWindow=*/true);
    QTest::qWait(300);
    return win.parts.fullscreen.state.active;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // A surface leaving is out of reach until its exit has played: its band hovered mid-way, it blinked in and went.
  void aBandHoveredMidExitBringsNothingBackUntilItHasGone() {
    const auto motion = withMotion();   // the exit's length is the motion's
    MainWindow win(nullptr, false);
    win.resize(1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.parts.fullscreen.toggleFullscreenKind(true);
    QTRY_VERIFY(win.parts.fullscreen.state.active);
    const auto at = [&win](QPoint p) { win.parts.fullscreen.state.pointer = win.mapToGlobal(p); win.parts.fullscreen.fsHoverTick(); };
    const QPoint mid(win.width() / 2, win.height() / 2);
    for (const QPoint band : {QPoint(win.width() / 2, 3), QPoint(win.width() - 3, win.height() / 2)}) {
      const auto up = [&win, band] { return band.y() == 3 ? win.parts.fullscreen.state.barsShown : win.parts.fullscreen.state.panelShown; };
      at(band);
      QVERIFY(up());
      QTest::qWait(700);
      at(mid);
      at(band);
      QVERIFY2(!up(), "called back mid-exit");
      QTest::qWait(stencil::gui::foldOutMs(band.y() == 3) + 100);
      QTRY_VERIFY2((at(band), up()), "the band brings it once the exit has played");
      QTest::qWait(700);
      at(mid);
      QTest::qWait(stencil::gui::foldOutMs(band.y() == 3) + 100);
    }
    win.parts.fullscreen.state.pointer.reset();
  }

  // A list a revealed row opened hangs below the keep band: the pointer moving onto it slid the row, and the
  // combo with it, away under the list (user report). Browser twin: tests/ui/fullscreen/stripPopup.test.js.
  void aComboListOpenFromTheRowsKeepsThemUp() {
    MainWindow win(nullptr, false);
    win.resize(1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.parts.fullscreen.toggleFullscreenKind(true);
    QTRY_VERIFY(win.parts.fullscreen.state.active);
    const auto at = [&win](QPoint p) { win.parts.fullscreen.state.pointer = win.mapToGlobal(p); win.parts.fullscreen.fsHoverTick(); };
    at(QPoint(win.width() / 2, 3));
    QVERIFY(win.parts.fullscreen.state.barsShown);
    QComboBox* combo = win.tools.imageFilter;
    QVERIFY(combo);
    QTRY_VERIFY(combo->isVisible());
    combo->showPopup();
    QTRY_VERIFY(QApplication::activePopupWidget() != nullptr);
    const QPoint below(win.width() / 2, win.height() - 40);
    at(below);
    QVERIFY2(win.parts.fullscreen.state.barsShown, "the rows slid away under their own open list");
    combo->hidePopup();
    QTRY_VERIFY(QApplication::activePopupWidget() == nullptr);
    at(below);
    QVERIFY2(!win.parts.fullscreen.state.barsShown, "with the list shut the pointer below takes the rows away");
    win.parts.fullscreen.state.pointer.reset();
  }

  // The view moved with no resize (a chat docked on top, its gap gone) between relayouts: the first reveal held the
  // picture at the old place, a little off (user report). Read where it rests at each move instead.
  void theFirstRevealHoldsThePictureWhereItIsNow() {
    MainWindow win(nullptr, false);
    QVERIFY(openLoaded(win));
    if (!enter(win, Qt::TopDockWidgetArea)) QSKIP("the pointer cannot be warped here");
    const auto at = [&win] { return win.canvas->mapTo(&win, QPoint(0, 0)); };
    win.centralLayout->setContentsMargins(0, 0, 0, 10);
    QTest::qWait(300);
    win.centralLayout->setContentsMargins(0, 10, 0, 0);   // down 10px, the same size: no resize reaches the view
    QTest::qWait(300);
    settleLayout(&win, 10000);
    const QPoint rest = at();
    const int foot = win.chatDock->mapTo(&win, QPoint(0, win.chatDock->height())).y();
    win.parts.fullscreen.state.pointer = win.mapToGlobal(QPoint(win.width() / 2, foot + 4));
    win.parts.fullscreen.fsHoverTick();
    QTRY_VERIFY(win.parts.fullscreen.state.barsShown);
    QTest::qWait(300);
    QVERIFY2((at() - rest).manhattanLength() <= 2, qPrintable(QStringLiteral("the picture moved from %1,%2 to %3,%4")
                                                                .arg(rest.x()).arg(rest.y()).arg(at().x()).arg(at().y())));
    win.parts.fullscreen.state.pointer.reset();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.fullscreenReveals.gui.moc"
