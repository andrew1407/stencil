// MainWindow GUI e2e — Copy image, Download, Share and Make a copy dragged off the toolbar (app/drag): dropped away,
// each opens the list its own gesture opens (double-click, right-click, click) with its top-left on
// the drop; released back on its button, or Escaped mid-drag, nothing opens and nothing runs.
// Shared ground is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "iconDragGui.hpp"
#include "iconDrag.hpp"
#include "uiTimings.hpp"

#include <QContextMenuEvent>
#include <QMenu>

namespace {
  // The first list to pop up: where it stood and its rows, then it is closed.
  struct MenuSeen {
    QPoint topLeft;
    QStringList rows;
    bool seen = false;
  };

  QStringList rowsOf(const QMenu* menu) {
    QStringList rows;
    for (const QAction* a : menu->actions())
      if (a->isVisible()) rows << (a->isSeparator() ? QStringLiteral("--") : a->text());
    return rows;
  }

  void catchMenu(MenuSeen& seen, int capMs = 3000) {
    auto* poll = new QTimer(qApp);
    poll->setInterval(5);
    QElapsedTimer clock;
    clock.start();
    QObject::connect(poll, &QTimer::timeout, poll, [poll, &seen, clock, capMs] {
      auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
      if (menu && menu->isVisible()) {
        seen.topLeft = menu->geometry().topLeft();
        seen.rows = rowsOf(menu);
        seen.seen = true;
        menu->close();
      }
      if (seen.seen || clock.elapsed() > capMs) {
        poll->stop();
        poll->deleteLater();
      }
    });
    poll->start();
  }
}  // namespace

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  // The list each button opens by its own gesture: Copy image's and Download's double-click, Share's right-click,
  // Make a copy's click.
  static MenuSeen opensByGesture(MainWindow& win, QAction* act) {
    MenuSeen seen;
    catchMenu(seen);
    QWidget* icon = win.buttonForAction(act);
    if (act == win.acts.saveImage || act == win.acts.copyImage) {
      iconMouse(icon, QEvent::MouseButtonDblClick, iconCentre(icon));
    } else if (act == win.acts.shareImage) {
      QContextMenuEvent e(QContextMenuEvent::Mouse, icon->rect().center(), iconCentre(icon));
      QApplication::sendEvent(icon, &e);
    } else {
      act->trigger();
    }
    QTest::qWaitFor([&seen] { return seen.seen; }, 3000);
    return seen;
  }

  static QList<QAction*> listed(MainWindow& win) {
    QList<QAction*> acts{win.acts.copyImage, win.acts.saveImage, win.acts.copyProject};
    if (win.buttonForAction(win.acts.shareImage)) acts.insert(1, win.acts.shareImage);   // no share sheet, no button
    return acts;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void droppedAwayEachOpensItsOwnListWithItsTopLeftOnTheDrop() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    settleLayout(&win, 150);
    const QPoint drop = win.scroll->mapToGlobal(QPoint(60, 50));
    for (QAction* act : listed(win)) {
      QWidget* icon = win.buttonForAction(act);
      QVERIFY2(icon && icon->isEnabled(), qPrintable(act->text()));
      const MenuSeen own = opensByGesture(win, act);
      QVERIFY2(own.seen && !own.rows.isEmpty(), qPrintable(act->text() + ": its own gesture opened no list"));
      QTRY_VERIFY(!QApplication::activePopupWidget());
      MenuSeen seen;
      catchMenu(seen);
      ModalSeen modal;
      catchModal(modal, 600);
      dragIcon(icon, drop, drop);
      QTRY_VERIFY2(seen.seen, qPrintable(act->text() + " dropped away opened no list"));
      QCOMPARE(seen.rows, own.rows);
      QCOMPARE(seen.topLeft, drop);
      QTest::qWait(stencil::support::uiTimings().doubleClickMs + 200);
      QVERIFY2(!modal.seen, qPrintable(act->text() + ": the drag also ran the button"));
      QTRY_VERIFY(!QApplication::activePopupWidget());
    }
  }

  void releasedBackOnItsButtonOrEscapedNothingOpens() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    settleLayout(&win, 150);
    const int wait = stencil::support::uiTimings().doubleClickMs + 300;
    for (QAction* act : listed(win)) {
      QWidget* icon = win.buttonForAction(act);
      QVERIFY(icon);
      MenuSeen seen;
      catchMenu(seen, wait);
      ModalSeen modal;
      catchModal(modal, wait);
      dragIcon(icon, win.scroll->mapToGlobal(QPoint(200, 160)), iconCentre(icon));
      QTest::qWait(wait + 50);
      QVERIFY2(!seen.seen && !modal.seen, qPrintable(act->text() + " released on its button opened something"));

      MenuSeen escaped;
      catchMenu(escaped, wait);
      ModalSeen escapedModal;
      catchModal(escapedModal, wait);
      liftIcon(icon);
      QVERIFY2(stencil::support::iconDragActive(icon), qPrintable(act->text() + " does not drag"));
      QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
      QApplication::sendEvent(icon->window(), &esc);
      iconMouse(icon, QEvent::MouseButtonRelease, win.scroll->mapToGlobal(QPoint(200, 160)));
      QTest::qWait(wait + 50);
      QVERIFY2(!escaped.seen && !escapedModal.seen, qPrintable(act->text() + " Escaped opened something"));
    }
  }

  // With no image the buttons are greyed and lift nothing.
  void aGreyedButtonDoesNotDrag() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    int greyed = 0;
    for (QAction* act : {win.acts.copyImage, win.acts.saveImage, win.acts.shareImage, win.acts.copyProject}) {
      for (QToolButton* b : win.findChildren<QToolButton*>()) {
        if (b->defaultAction() != act || b->isEnabled()) continue;
        ++greyed;
        liftIcon(b);
        QVERIFY2(!stencil::support::iconDragActive(b), qPrintable(act->text() + " greyed still drags"));
        iconMouse(b, QEvent::MouseButtonRelease, iconCentre(b) + QPoint(0, 40));
      }
    }
    QVERIFY2(greyed >= 3, "no greyed Copy image, Download or Make a copy button to lift");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.menuDrops.gui.moc"
