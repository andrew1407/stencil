// MainWindow GUI e2e — Hover after a modal loop: the widget a still pointer rests on is entered
// and its cursor put back on the window once a dialog or a popover closes over it. Shared ground
// is in MainWindow.gui.hpp; the resync itself is support/modal/hoverResync.cpp.
#include "../../MainWindow.gui.hpp"
#include "hoverResync.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  // Counts the cursor the window is handed: macOS repaints the pointer only on a change.
  struct CursorChanges : QObject {
    int seen = 0;
    bool eventFilter(QObject*, QEvent* e) override {
      if (e->type() == QEvent::CursorChange) ++seen;
      return false;
    }
  };

  // A modal over the window, closed by Escape as a user would; exec() returns once it is down.
  static void runModal(MainWindow& win, const std::function<void()>& beforeClose = {}) {
    QDialog dlg(&win);
    dlg.resize(240, 160);
    QTimer::singleShot(40, &dlg, [&dlg, beforeClose] {
      if (beforeClose) beforeClose();
      QTest::keyClick(&dlg, Qt::Key_Escape);
    });
    dlg.exec();
  }

  static void showWindow(MainWindow& win) {
    win.resize(1000, 700);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // Qt never entered the logo (no platform Enter came); the resync does, so its hover plays.
  void theResyncEntersTheWidgetQtLeftUnhovered() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    showWindow(win);
    QToolButton* logo = win.tools.logoBtn;
    QCursor::setPos(logo->mapToGlobal(logo->rect().center()));
    QVERIFY2(!logo->underMouse(), "no platform Enter was sent, so nothing is hovered yet");
    stencil::support::resyncHover(&win);
    QVERIFY2(logo->underMouse(), "the logo under the pointer was never entered");
    QVERIFY2(win.tools.logoFx->property("fxActive").toBool(), "and its hover never started");
  }

  // The shape a closed dialog left is replaced by the plain spot's, and handed over afresh even
  // where Qt thinks the window already wears it — the screen may still show the dialog's.
  void aClosedModalHandsTheCursorBackAfresh() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    showWindow(win);
    QWidget* plain = win.tools.imageSizeInfo;   // the size line: text, nothing to press
    QVERIFY(plain && plain->isVisible());
    QCOMPARE(plain->cursor().shape(), Qt::ArrowCursor);
    QCursor::setPos(plain->mapToGlobal(plain->rect().center()));
    win.windowHandle()->setCursor(Qt::PointingHandCursor);
    CursorChanges changes;
    win.windowHandle()->installEventFilter(&changes);
    runModal(win, [&changes] { changes.seen = 0; });   // only what the close hands over
    QTRY_VERIFY2(changes.seen >= 2, "the close never re-applied the cursor");
    QCOMPARE(win.windowHandle()->cursor().shape(), Qt::ArrowCursor);
  }

  // The in-window popover: Escape takes it down, and the pointer's cursor is handed over afresh.
  void aClosedPopoverHandsTheCursorBackAfresh() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    showWindow(win);
    QToolButton* icon = nullptr;
    for (auto it = win.parts.popover.state.buttons.cbegin(); it != win.parts.popover.state.buttons.cend(); ++it)
      if (it.value() == win.acts.settings) icon = static_cast<QToolButton*>(it.key());
    QVERIFY(icon);
    QWidget* plain = win.tools.imageSizeInfo;
    CursorChanges changes;
    bool opened = false;
    QTimer::singleShot(40, &win, [&] {
      opened = win.parts.popover.state.active;
      QCursor::setPos(plain->mapToGlobal(plain->rect().center()));
      win.windowHandle()->installEventFilter(&changes);
      if (win.parts.popover.state.active) QTest::keyClick(win.parts.popover.state.active, Qt::Key_Escape);
    });
    win.parts.popover.state.anchor = icon;
    win.acts.settings->trigger();
    QVERIFY2(opened, "the icon's popover never opened");
    QTRY_VERIFY2(changes.seen >= 2, "the close never re-applied the cursor");
    QCOMPARE(win.windowHandle()->cursor().shape(), Qt::ArrowCursor);
  }

  // Another app over the window with the pointer on a control: no Leave came and it stayed hovered (user report).
  // Deactivated, it leaves; active again, what the pointer rests on is entered afresh.
  void aDeactivatedWindowDropsItsHoverAndTakesItBackOnReturn() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    showWindow(win);
    QToolButton* logo = win.tools.logoBtn;
    QCursor::setPos(logo->mapToGlobal(logo->rect().center()));
    stencil::support::resyncHover(&win);
    QVERIFY(logo->underMouse());
    QEvent away(QEvent::WindowDeactivate);
    QCoreApplication::sendEvent(&win, &away);
    QVERIFY2(!logo->underMouse(), "the window lost its place and kept the hover");
    QEvent back(QEvent::WindowActivate);
    QCoreApplication::sendEvent(&win, &back);
    QTRY_VERIFY2(logo->underMouse(), "back in front, the control under the pointer is hovered again");
  }

  // A window a toolbar button opened took the pointer before its Leave: the next button entered puts the old one out.
  void enteringAButtonDarkensASiblingLeftLit() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    showWindow(win);
    QHash<QWidget*, QList<QToolButton*>> rows;   // the toolbar's buttons stand in row widgets
    for (QToolButton* b : win.findChild<QToolBar*>("mainToolbar")->findChildren<QToolButton*>())
      if (b->isVisible() && b->isEnabled()) rows[b->parentWidget()] << b;
    QList<QToolButton*> row;
    for (const QList<QToolButton*>& r : rows)
      if (r.size() > row.size()) row = r;
    QVERIFY(row.size() >= 3);
    QCursor::setPos(row[2]->mapToGlobal(row[2]->rect().center()));
    if (!row[2]->rect().contains(row[2]->mapFromGlobal(QCursor::pos()))) QSKIP("this platform cannot place the pointer");
    row[0]->setAttribute(Qt::WA_UnderMouse, true);
    QEvent enter(QEvent::Enter);
    QCoreApplication::sendEvent(row[2], &enter);
    QVERIFY2(!row[0]->underMouse(), "a lens the pointer left long ago kept its hover");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.hoverResync.gui.moc"
