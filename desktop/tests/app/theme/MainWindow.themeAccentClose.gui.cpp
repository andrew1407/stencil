// MainWindow GUI e2e — An outside press closing the accent popover, from both routes.
// Shared ground is in themeAccent.gui.hpp, over MainWindow.gui.hpp.
#include "themeAccent.gui.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // A popover must close on a click OUTSIDE it, from BOTH routes that open the accent picker, and
  // whether Qt delivers that press or not: exec() is app-modal, so the platform drops some presses.
  void accentPopoverClosesOnOutsidePress() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(showWithPicture(win));
    QToolButton* logo = win.tools.logoBtn;
    QVERIFY(logo && win.canvas);
    const QPoint c = logo->rect().center();
    // A toolbar icon that is not the logo, and NOT one the open popover's box covers: a press on a
    // covered icon is a press ON the window (onOpenBox). The SETTINGS cluster's ℹ sits clear of it.
    QToolButton* other = visibleButtonFor(win.parts.popover.state.buttons, win.acts.info);
    QVERIFY2(other, "no visible Help button to press outside on");

    enum Route { STICKY, PEEK };
    // Open the picker by `route`, press outside on `target`, and report whether the
    // popover opened and then went.
    const auto outsidePressCloses = [&](Route route, QWidget* target, const char* what) {
      bool opened = false, closed = false, notModal = false;
      // A press on another icon also opens that icon's own window (browser parity): taken here.
      QString followed;
      QTimer follow;
      QObject::connect(&follow, &QTimer::timeout, &win, [&] {
        auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!d || d == win.parts.popover.state.active.data() || d->objectName() == QLatin1String("accentPopover")) return;
        followed = d->windowTitle();
        d->reject();
      });
      follow.start(40);
      QTimer::singleShot(120, &win, [&] {
        opened = win.parts.popover.state.active &&
                 win.parts.popover.state.active->objectName() == QLatin1String("accentPopover") &&
                 win.parts.popover.state.active->isVisible();
        // THE mechanism: the popover must not be MODAL. An application-modal dialog marks this window
        // blockedByModalWindow, and Qt then drops every press aimed at it before any filter runs.
        notModal = !QApplication::activeModalWidget() && win.parts.popover.state.active &&
                   !win.parts.popover.state.active->isModal() && win.isEnabled();
        const QPoint local = target->rect().center();
        const QPoint at = target->mapToGlobal(local);
        // A real press, press + release, exactly as the window system delivers it now
        // that the popover no longer blocks this window.
        QMouseEvent press(QEvent::MouseButtonPress, local, at, Qt::LeftButton,
                          Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(target, &press);
        QMouseEvent rel(QEvent::MouseButtonRelease, local, at, Qt::LeftButton,
                        Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(target, &rel);
        closed = !win.parts.popover.state.active || win.parts.popover.state.active->isHidden();
        if (win.parts.popover.state.active && !win.parts.popover.state.active->isHidden()) win.parts.popover.state.active->reject();
      });
      if (route == STICKY) {
        QContextMenuEvent ctx(QContextMenuEvent::Mouse, c, logo->mapToGlobal(c));
        QApplication::sendEvent(logo, &ctx);      // blocks in exec until the timer acts
      } else {
        logo->setAttribute(Qt::WA_UnderMouse, true);
        QTest::keyPress(&win, Qt::Key_Alt);       // ditto, via the peek
        logo->setAttribute(Qt::WA_UnderMouse, false);
        QTest::keyRelease(&win, Qt::Key_Alt);
      }
      QVERIFY2(opened, qPrintable(QString("%1: the popover never opened").arg(what)));
      QVERIFY2(notModal,
               qPrintable(QString("%1: the popover is application-modal — Qt will drop "
                                  "the outside press before any filter sees it").arg(what)));
      QVERIFY2(closed, qPrintable(QString("%1: the popover survived a press outside it")
                                      .arg(what)));
      QVERIFY(!win.parts.popover.state.active);
      // The closing click is spent: no icon may re-open what it just dismissed.
      QVERIFY2(!win.parts.popover.state.clickTimer->isActive(),
               qPrintable(QString("%1: the dismissing click armed a re-open").arg(what)));
      QVERIFY2(!win.tools.logoClickTimer->isActive(),
               qPrintable(QString("%1: the dismissing click armed the accent cycle").arg(what)));
      QTest::qWait(320);   // past both deferred-click delays…
      QVERIFY2(!win.parts.popover.state.active, qPrintable(QString("%1: it came back").arg(what)));
      // …and the nested loop really unwound: the OUTER loop is running our timers again.
      bool alive = false;
      QTimer::singleShot(0, &win, [&alive] { alive = true; });
      QTRY_VERIFY2(alive, qPrintable(QString("%1: the nested event loop leaked").arg(what)));
      follow.stop();
      QVERIFY2(followed.isEmpty() == (target == win.canvas),
               qPrintable(QString("%1: an icon press opens that icon's window, a canvas press nothing (got \"%2\")")
                              .arg(what, followed)));
    };

    outsidePressCloses(STICKY, win.canvas, "sticky + canvas press");
    outsidePressCloses(STICKY, other, "sticky + toolbar press");
    outsidePressCloses(PEEK, win.canvas, "peek + canvas press");
    outsidePressCloses(PEEK, other, "peek + toolbar press");
  }

  // A right-click on the logo over its open sticky popover closes it; the press's context-menu
  // event (Qt sends one after a consumed press) must not stack a second popover (user report).
  void logoRightClickClosesItsPopover() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(showWithPicture(win));
    QToolButton* logo = win.tools.logoBtn;
    const QPoint c = logo->rect().center();
    int opens = 0;
    bool closed = false;
    QObject::connect(win.acts.accent, &QAction::triggered, &win, [&opens] { ++opens; });
    QTimer::singleShot(120, &win, [&] {
      QTest::mousePress(logo, Qt::RightButton, Qt::NoModifier, c);
      QContextMenuEvent ctx(QContextMenuEvent::Mouse, c, logo->mapToGlobal(c));
      QApplication::sendEvent(logo, &ctx);
      QTest::mouseRelease(logo, Qt::RightButton, Qt::NoModifier, c);
      closed = !win.parts.popover.state.active || win.parts.popover.state.active->isHidden();
      if (!closed) win.parts.popover.state.active->reject();
    });
    QContextMenuEvent open(QContextMenuEvent::Mouse, c, logo->mapToGlobal(c));
    QApplication::sendEvent(logo, &open);   // blocks in exec until the timer acts
    QTest::qWait(320);
    QCOMPARE(opens, 1);
    QVERIFY2(closed, "a right-click on the logo left its sticky popover open");
    QVERIFY(!win.parts.popover.state.active);
    QVERIFY2(!win.parts.popover.dismissClickArmed(), "the context-menu event left the dismiss latch armed");
  }

};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.themeAccentClose.gui.moc"
