// MainWindow GUI e2e — a tabbed popover's height on a tab switch: the FIRST switch to a page never
// shown eases like every later one (Open Image's Blank tab jumped there), and the Pairing window's tabs
// ease its window to each one's own height. Ground: MainWindow.gui.hpp.
#include "../../../MainWindow.gui.hpp"
#include "OpenImageDialog.hpp"
#include "PairDialog.hpp"

#include <QContextMenuEvent>
#include <QTabWidget>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // The distinct heights `w` passes through over ~500 ms, sampled every 35 ms.
  static QList<int> sampleHeights(QWidget* w) {
    QList<int> seen{w->height()};
    for (int i = 0; i < 15; ++i) {
      settle([] { return false; }, 35);
      if (w->height() != seen.last()) seen << w->height();
    }
    return seen;
  }

  static QToolButton* popoverIcon(MainWindow& win, QAction* act) {
    for (auto it = win.pop.buttons.cbegin(); it != win.pop.buttons.cend(); ++it) {
      auto* b = static_cast<QToolButton*>(it.key());
      if (it.value() == act && b->isVisible() && it.value()->isEnabled()) return b;
    }
    return nullptr;
  }

  // Right-click is the popover gesture; `inside` runs within its nested loop, then it is dismissed.
  static bool asPopover(MainWindow& win, QAction* act, const std::function<void(QDialog*)>& inside) {
    QToolButton* icon = popoverIcon(win, act);
    if (!icon) return false;
    bool saw = false;
    QTimer::singleShot(600, &win, [&] {
      if (auto* dlg = qobject_cast<QDialog*>(win.pop.active.data()); dlg && win.pop.overlay) {
        saw = true;
        inside(dlg);
      }
      win.dismissPopover();
    });
    QContextMenuEvent ctx(QContextMenuEvent::Mouse, icon->rect().center(), icon->mapToGlobal(icon->rect().center()));
    QApplication::sendEvent(icon, &ctx);
    settle([&] { return saw && !win.pop.active; }, 8000);
    return saw;
  }

  static QString heights(const QList<int>& hs) {
    QStringList s;
    for (int h : hs) s << QString::number(h);
    return s.join(QStringLiteral(" → "));
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void theFirstSwitchToBlankEasesThePopover() {
    const auto motion = withMotion();
    MainWindow win(nullptr, false);
    win.resize(1250, 980);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QList<int> toBlank, overlayAt;
    QVERIFY2(asPopover(win, win.acts.open, [&](QDialog* dlg) {
      dlg->findChild<QTabWidget*>(QStringLiteral("oiTabs"))->setCurrentIndex(2);
      toBlank = sampleHeights(dlg);
      overlayAt = {win.pop.overlay->height()};
    }), "right-click on Open Image must open the compact popover");
    QVERIFY2(toBlank.size() >= 4, qPrintable("the first switch to Blank jumped: " + heights(toBlank)));
    QCOMPARE(overlayAt.value(0), toBlank.last());
  }

  void thePairingWindowEasesBetweenItsTabs() {
    const auto motion = withMotion();
    MainWindow win(nullptr, false);
    win.resize(1250, 980);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QList<int> toJoin, toAdvanced, joinAgain, back;
    int joinPage = 0, advancedPage = 0;
    // Looked for until it is up, then left its 300 ms to land: one fixed look missed a slow open, nothing
    // rejected the window and exec() never returned.
    QTimer probe;
    connect(&probe, &QTimer::timeout, &win, [&] {
      auto* dlg = qobject_cast<stencil::gui::PairDialog*>(QApplication::activeModalWidget());
      if (!dlg) return;
      probe.stop();
      QTimer::singleShot(300, dlg, [&, dlg] {
        auto* tabs = dlg->findChild<QTabWidget*>(QStringLiteral("pairTabs"));
        tabs->setCurrentIndex(1);
        toJoin = sampleHeights(dlg);
        joinPage = tabs->height();
        tabs->setCurrentIndex(2);
        toAdvanced = sampleHeights(dlg);
        advancedPage = tabs->height();
        tabs->setCurrentIndex(1);
        joinAgain = sampleHeights(dlg);
        tabs->setCurrentIndex(0);
        back = sampleHeights(dlg);
        dlg->reject();
      });
    });
    probe.start(25);
    win.openPairDialog();
    QVERIFY2(toJoin.size() >= 4 && toJoin.last() < toJoin.first(), qPrintable("Host → Join: " + heights(toJoin)));
    QVERIFY2(back.size() >= 4 && back.last() == toJoin.first(), qPrintable("Join → Host: " + heights(back)));
    // Each tab takes its own height: Advanced's TURN rows grow the window, and Join takes it back.
    QVERIFY2(advancedPage > joinPage, qPrintable(QStringLiteral("Advanced %1, Join %2").arg(advancedPage).arg(joinPage)));
    QVERIFY2(toAdvanced.size() >= 4 && toAdvanced.last() > toJoin.last(), qPrintable("Join → Advanced: " + heights(toAdvanced)));
    QVERIFY2(joinAgain.size() >= 4 && joinAgain.last() == toJoin.last(), qPrintable("Advanced → Join: " + heights(joinAgain)));

    QList<int> asPop, overlayAt;
    if (!asPopover(win, win.acts.pair, [&](QDialog* dlg) {
          dlg->findChild<QTabWidget*>(QStringLiteral("pairTabs"))->setCurrentIndex(1);
          asPop = sampleHeights(dlg);
          overlayAt = {win.pop.overlay->height()};
        }))
      QSKIP("no Pairing icon on this toolbar");
    QVERIFY2(asPop.size() >= 4, qPrintable("as a popover, Host → Join: " + heights(asPop)));
    QCOMPARE(overlayAt.value(0), asPop.last());
  }

  // A double-click on the pairing icon opens its window in the popover shape, as Projects' does, and
  // the window stays open (user report: it vanished). Press, release, dblclick, release, as on screen.
  void aDoubleClickOpensThePairingPopover() {
    const auto motion = withMotion();
    MainWindow win(nullptr, false);
    win.resize(1250, 980);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QAction* act = win.acts.pair;
    settle([&] { return popoverIcon(win, act) != nullptr; }, 2000);
    QToolButton* icon = popoverIcon(win, act);
    QVERIFY2(icon, "the pairing icon is a popover-wired dialog icon");
    const char* kind = "pairDialog";
    bool opened = false, inOverlay = false, stayed = false, done = false;
    QTimer::singleShot(700, &win, [&] {
      QDialog* dlg = win.pop.active;
      opened = dlg && dlg->objectName() == QLatin1String(kind);
      inOverlay = dlg && !dlg->isWindow() && dlg->parentWidget() == win.pop.overlay.data();
      QTimer::singleShot(900, &win, [&] {
        stayed = win.pop.active && win.pop.active->objectName() == QLatin1String(kind) && win.pop.active->isVisible();
        if (win.pop.active) win.dismissPopover();
        else if (QWidget* modal = QApplication::activeModalWidget()) static_cast<QDialog*>(modal)->reject();
        done = true;
      });
    });
    const QPoint hit = icon->rect().center();
    for (QEvent::Type t : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease, QEvent::MouseButtonDblClick,
                           QEvent::MouseButtonRelease}) {
      QMouseEvent e(t, QPointF(hit), icon->mapToGlobal(QPointF(hit)), Qt::LeftButton,
                    t == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
      QApplication::sendEvent(icon, &e);
    }
    settle([&] { return done && !win.pop.active; }, 8000);
    QVERIFY2(opened, "a double-click must open the window as the compact popover");
    QVERIFY2(inOverlay, "the popover is a child of its overlay, never its own window");
    QVERIFY2(stayed, "the popover must stay open after the double-click");
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.popoverTabs.gui.moc"
