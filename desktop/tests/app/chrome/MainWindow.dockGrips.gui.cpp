// MainWindow GUI e2e — the side panel's and the docked chat's resize grips keep under what floats over the
// window: a toolbar popover and a dialog's blurred backdrop (app/chrome/DockChrome.cpp raiseUnderBackdrop).
// Shared ground (helpers, the loaded window, the motion pins) is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "../../../src/support/modal/ModalBackdrop.hpp"

#include <QDialog>
#include <QSplitter>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // A grip moves with its edge in the same pass as the resize, never a beat behind (browser
  // components/fullscreen.css: an eased handle trailed its list by hundreds of px under the drag).
  void resizeGripsTrackTheirEdgeWithoutLag() {
    MainWindow win(nullptr, false);
    win.resize(1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.chatDock->show();
    win.addDockWidget(Qt::RightDockWidgetArea, win.chatDock);
    settleLayout(&win, 120);
    QWidget* grip = win.parts.dockChrome.panelGrip;
    QWidget* edge = win.parts.dockChrome.chatEdge;
    QVERIFY(grip && edge);
    for (int width : {300, 420, 360, 280}) {
      win.editor->resizeDocks({win.selPanel}, {width}, Qt::Horizontal);
      win.resizeDocks({win.chatDock}, {width + 40}, Qt::Horizontal);
      QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
      QCoreApplication::processEvents();
      const int panelLeft = win.selPanel->mapTo(&win, QPoint(0, 0)).x();
      QVERIFY2(grip->isVisible() && edge->isVisible(), "both grips are up while their edges move");
      QCOMPARE(grip->geometry().right() + 1, panelLeft);
      QCOMPARE(edge->geometry().left(), win.chatDock->geometry().left());
    }
  }

  // A double-click on a resizer gives back the default size: the panel's width, the chat's band, the composer's height.
  void doubleClickingAResizerRestoresTheDefault() {
    MainWindow win(nullptr, false);
    win.resize(1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.chatDock->show();
    win.addDockWidget(Qt::RightDockWidgetArea, win.chatDock);
    settleLayout(&win, 120);
    auto* grip = win.parts.dockChrome.panelGrip;
    auto* edge = win.parts.dockChrome.chatEdge;
    QVERIFY(grip && edge && grip->isVisible() && edge->isVisible());
    const int panelDefault = win.selPanel->width();
    const int chatDefault = win.chatDock->width();
    win.editor->resizeDocks({win.selPanel}, {panelDefault - 120}, Qt::Horizontal);
    win.resizeDocks({win.chatDock}, {chatDefault + 150}, Qt::Horizontal);
    settleLayout(&win, 60);
    QVERIFY(win.selPanel->width() != panelDefault && win.chatDock->width() != chatDefault);
    QTest::mouseDClick(grip, Qt::LeftButton, {}, grip->rect().center());
    QTest::mouseDClick(edge, Qt::LeftButton, {}, edge->rect().center());
    settleLayout(&win, 60);
    QTRY_COMPARE(win.selPanel->width(), panelDefault);
    QTRY_VERIFY2(qAbs(win.chatDock->width() - chatDefault) <= 1, "the chat's band, within the layout's pixel of rounding");

    auto* split = win.chatDock->findChild<QSplitter*>(QStringLiteral("chatSplitter"));
    QVERIFY(split && split->count() > 1);
    const int composer = split->sizes().last();
    QList<int> grown = split->sizes();
    grown.last() += 90;
    grown.first() -= 90;
    split->setSizes(grown);
    QVERIFY(split->sizes().last() != composer);
    QSplitterHandle* h = split->handle(1);
    QTest::mouseDClick(h, Qt::LeftButton, {}, h->rect().center());
    QCOMPARE(split->sizes().last(), composer);
  }

  // A toolbar popover and a dialog's blurred backdrop cover the resize grips: re-placed after either is up
  // (a relayout under the popover), the grips stay under it.
  void resizeGripsStayUnderAModalBackdrop() {
    MainWindow win(nullptr, false);
    win.resize(1100, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.chatDock->show();
    settleLayout(&win, 120);
    const auto gripsUnder = [&win](QWidget* cover, const char* what) {
      win.parts.dockChrome.positionPanelGrip();
      win.parts.dockChrome.positionChatEdge();
      const QObjectList& order = win.children();   // back to front
      for (QWidget* g : {static_cast<QWidget*>(win.parts.dockChrome.panelGrip), static_cast<QWidget*>(win.parts.dockChrome.chatEdge)})
        if (g && g->isVisible()) QVERIFY2(order.indexOf(g) < order.indexOf(cover), what);
    };
    QWidget popover(&win);   // stands in for MainWindow::execMaybePopover's overlay
    popover.setObjectName(QStringLiteral("popoverOverlay"));
    popover.show();
    popover.raise();
    gripsUnder(&popover, "a grip painted over a toolbar popover");
    QDialog dlg(&win);
    auto* bd = stencil::support::ModalBackdrop::behind(&dlg, &win);
    QVERIFY(bd);
    gripsUnder(bd, "a grip painted over the dialog's backdrop");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.dockGrips.gui.moc"
