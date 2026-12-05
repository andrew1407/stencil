// MainWindow GUI e2e — Dragging a toolbar icon in fullscreen: the revealed rows stay up while the
// drag is live however far the pointer goes, and fold once it drops; a row folded under a live drag
// still lets the icon drop where it is released. Shared ground is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "iconDragGui.hpp"
#include "iconDrag.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  // Fullscreen with the tool rows revealed under a pointer warped into the top band.
  static bool revealRows(MainWindow& win) {
    win.parts.fullscreen.toggleFullscreen();
    QTest::qWait(120);
    const QPoint top = win.mapToGlobal(QPoint(win.width() / 2, stencil::gui::FullscreenController::REVEAL_TOP + 4));
    QCursor::setPos(top);
    if (QCursor::pos() != top) return false;
    win.parts.fullscreen.fsHoverTick();
    return QTest::qWaitFor([&win] { return win.parts.fullscreen.state.barsShown && !win.parts.view.barsAnim; }, 2000);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void theRevealedRowsStayUpUntilTheDrop() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    settleLayout(&win, 150);
    if (!revealRows(win)) QSKIP("the pointer cannot be warped here");
    QWidget* icon = win.buttonForAction(win.acts.settings);
    QVERIFY(icon && icon->isVisible());
    stencil::guitest::liftIcon(icon);
    QVERIFY(stencil::support::anyIconDragActive());
    const QPoint low = win.mapToGlobal(QPoint(win.width() / 2, win.height() - 60));
    QCursor::setPos(low);
    win.parts.fullscreen.fsHoverTick();
    QTest::qWait(300);
    QVERIFY2(win.parts.fullscreen.state.barsShown && icon->isVisible(), "a live drag keeps the rows that hold its icon");
    stencil::guitest::ModalSeen seen;
    stencil::guitest::catchModal(seen);
    stencil::guitest::dropIcon(icon, low);
    QTRY_VERIFY2(seen.seen, "the icon dropped away from the rows opens its dialog");
    QTRY_VERIFY2(!win.parts.fullscreen.state.barsShown, "after the drop the rows fold away from the pointer");
  }

  // The chat icon dragged in fullscreen, the chat open beside the rows: tips held off over every top-level window
  // while some close under the walk (a crash report: holdTips read a window gone mid-walk).
  void theChatIconDragsInFullscreenWithTheChatOpen() {
    const auto motion = withMotion();
    for (bool pinned : {true, false}) {
      MainWindow win(nullptr, /*restoreLast=*/false);
      QVERIFY(openLoaded(win) && win.canvas->hasImage());
      win.acts.chat->setChecked(true);
      QTRY_VERIFY(win.chatDock->isVisible());
      settleLayout(&win, 150);
      if (!revealRows(win)) QSKIP("the pointer cannot be warped here");
      if (!pinned) if (auto* lock = win.chatDock->findChild<QToolButton*>(QStringLiteral("chatFsLock"))) lock->click();
      QWidget* icon = win.buttonForAction(win.acts.chat);
      QVERIFY(icon && icon->isVisible());
      stencil::guitest::liftIcon(icon);
      const QPoint mid = win.mapToGlobal(QPoint(win.width() / 2, win.height() / 2));
      for (int i = 0; i < 6; ++i) {
        stencil::guitest::iconMouse(icon, QEvent::MouseMove, mid + QPoint(i * 20, i * 10));
        QTest::qWait(40);
      }
      stencil::guitest::dropIcon(icon, mid);
      QTRY_VERIFY(!stencil::support::anyIconDragActive());
      QTRY_VERIFY(win.chatDock->isVisible());
    }
  }

  void anIconWhoseRowFoldsUnderTheDragStillDrops() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    settleLayout(&win, 150);
    QWidget* icon = win.buttonForAction(win.acts.settings);
    QVERIFY(icon && icon->isVisible());
    stencil::guitest::liftIcon(icon);
    QWidget* row = icon->parentWidget();
    row->hide();
    const QPoint drop = win.scroll->mapToGlobal(QPoint(win.scroll->width() / 3, win.scroll->height() / 3));
    stencil::guitest::ModalSeen seen;
    stencil::guitest::catchModal(seen);
    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(win.mapFromGlobal(drop)), QPointF(drop),
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&win, &release);
    QTRY_VERIFY2(seen.seen, "the release the window took still drops the icon");
    QVERIFY(!stencil::support::iconDragActive(icon));
    row->show();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.toolbarDragsFullscreen.gui.moc"
