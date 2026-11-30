// MainWindow GUI e2e — the narrow-window steps (app/narrow/NarrowLayout, browser css/animations/responsive.css):
// the points panel stacking under the canvas at 960, a dialog's width cap, the chat as a centred modal at 680,
// and widening putting back the side panel's width and the chat's dock. Shared ground is MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "../../../src/app/narrow/NarrowLayout.hpp"

#include <QDialog>

namespace {
  void resizeTo(stencil::gui::MainWindow& win, int width, int height) {
    win.resize(width, height);
    settleLayout(&win, 60);
  }
}  // namespace

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // 961 keeps the side panel; 960 stacks it under the canvas at the editor's width with no grip; widened, the
  // side and the user's width come back.
  void thePanelStacksUnderTheCanvasAt960() {
    MainWindow win(nullptr, false);
    resizeTo(win, 1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    resizeTo(win, 961, 800);
    win.editor->resizeDocks({win.selPanel}, {330}, Qt::Horizontal);
    settleLayout(&win, 60);
    const int sideWidth = win.selPanel->width();
    const int wideMinH = win.minimumSize().height();
    QCOMPARE(win.editor->dockWidgetArea(win.selPanel), Qt::RightDockWidgetArea);
    QCOMPARE(win.narrow->step(), stencil::support::WidthStep::WIDE);
    QVERIFY(!win.property("narrow960").toBool());
    QVERIFY(win.parts.dockChrome.panelGrip->isVisible());

    resizeTo(win, 960, 800);
    QVERIFY2(win.minimumSize().height() <= wideMinH + 12,
             "stacked, the canvas gives up the header's floor: the window's own floor barely moves");
    QCOMPARE(win.narrow->step(), stencil::support::WidthStep::TABLET);
    QVERIFY(win.property("narrow960").toBool());
    QCOMPARE(win.editor->dockWidgetArea(win.selPanel), Qt::BottomDockWidgetArea);
    QVERIFY2(win.selPanel->width() >= win.editor->width() - 2, "stacked, the panel spans the editor");
    QVERIFY2(!win.parts.dockChrome.panelGrip->isVisible(), "no drag handle under the canvas");
    QVERIFY(win.selPanel->widget()->isVisible());

    // The fold keeps the header (the tabs) and drops the list; the toggle opens it again.
    win.acts.panel->setChecked(false);
    settleLayout(&win, 60);
    QVERIFY(win.selPanel->isVisible());
    QVERIFY(!win.selPanel->widget()->isVisible());
    QVERIFY(win.narrow->panelFolded());
    QVERIFY(win.selPanel->property("panelFolded").toBool());
    QVERIFY(win.selPanel->height() < 80);
    win.acts.panel->setChecked(true);
    settleLayout(&win, 60);
    QVERIFY(win.selPanel->widget()->isVisible());
    QVERIFY(!win.narrow->panelFolded());

    resizeTo(win, 1200, 800);
    QCOMPARE(win.editor->dockWidgetArea(win.selPanel), Qt::RightDockWidgetArea);
    QTRY_VERIFY2(qAbs(win.selPanel->width() - sideWidth) <= 1, "the user's side width is back");
    QVERIFY(win.parts.dockChrome.panelGrip->isVisible());
    QVERIFY(!win.property("narrow960").isValid());
  }

  // Folded while stacked, widening hides the panel as the side fold does; the chevron reopens it.
  void aFoldedStackedPanelWidensHidden() {
    MainWindow win(nullptr, false);
    resizeTo(win, 1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    resizeTo(win, 900, 800);
    win.acts.panel->setChecked(false);
    settleLayout(&win, 60);
    QVERIFY(win.narrow->panelFolded());
    resizeTo(win, 1200, 800);
    QVERIFY(win.selPanel->isHidden());
    QCOMPARE(win.editor->dockWidgetArea(win.selPanel), Qt::RightDockWidgetArea);
    QVERIFY(win.tools.panelReopenBtn->isVisible());
  }

  // #settings-modal, .app-modal: capped at the window less 28px under 960, the window less 24px under 460.
  void aDialogIsCappedToTheNarrowWindow() {
    MainWindow win(nullptr, false);
    resizeTo(win, 1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    const auto shownWidth = [&win](int fixed) {
      QDialog dlg(&win);
      dlg.setFixedWidth(fixed);
      dlg.resize(fixed, 300);
      dlg.show();
      QCoreApplication::processEvents();
      const int w = dlg.width();
      dlg.hide();
      return w;
    };
    QCOMPARE(shownWidth(800), 800);
    resizeTo(win, 961, 800);
    QCOMPARE(shownWidth(940), 940);
    resizeTo(win, 700, 800);
    QCOMPARE(shownWidth(800), win.width() - 28);
    QCOMPARE(shownWidth(500), 500);
    resizeTo(win, 460, 700);
    if (win.width() > 460) QSKIP("the window's own minimum is wider than 460 here");
    QCOMPARE(shownWidth(300), win.width() - 24);
    QDialog tall(&win);
    tall.resize(300, 900);
    tall.show();
    QCoreApplication::processEvents();
    QVERIFY(tall.height() <= int(win.height() * 0.92));
    QVERIFY(tall.property("narrow460").toBool());
  }

  // ≤680 an open chat is the centred modal over a backdrop, its placement buttons gone; at 681 it docks again.
  void theChatIsAModalAt680() {
    MainWindow win(nullptr, false);
    resizeTo(win, 1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.addDockWidget(Qt::RightDockWidgetArea, win.chatDock);
    win.chatDock->show();
    settleLayout(&win, 60);
    QWidget* placement = win.chatDock->findChild<QWidget*>(QStringLiteral("chatPlacement"));
    QVERIFY(placement && placement->isVisible());

    resizeTo(win, 681, 760);
    QVERIFY(!win.chatDock->isFloating());
    QVERIFY(!win.narrow->chatModal());

    resizeTo(win, 680, 760);
    QCOMPARE(win.width(), 680);
    QVERIFY(win.narrow->chatModal());
    QVERIFY(win.chatDock->isFloating());
    QCOMPARE(win.chatDock->geometry(), win.narrow->chatModalRect());
    QCOMPARE(win.chatDock->width(), std::min(420, win.width() - 24));
    QCOMPARE(win.chatDock->height(), std::min(560, win.height() - 24));
    QCOMPARE(win.chatDock->geometry().center(), win.geometry().center());
    QVERIFY(!placement->isVisible());
    auto* scrim = win.findChild<QWidget*>(QStringLiteral("chatBackdrop"));
    QVERIFY(scrim && scrim->isVisible());
    QCOMPARE(scrim->geometry(), win.rect());

    resizeTo(win, 681, 760);
    QVERIFY(!win.chatDock->isFloating());
    QCOMPARE(win.dockWidgetArea(win.chatDock), Qt::RightDockWidgetArea);
    QVERIFY(placement->isVisible());
    QVERIFY(!scrim->isVisible());
  }

  // A press on the backdrop closes the modal chat, as the browser's #chat-backdrop does.
  void theBackdropClosesTheChat() {
    MainWindow win(nullptr, false);
    resizeTo(win, 600, 700);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.acts.chat->setChecked(true);
    settleLayout(&win, 60);
    QVERIFY(win.chatDock->isVisible() && win.chatDock->isFloating());
    auto* scrim = win.findChild<QWidget*>(QStringLiteral("chatBackdrop"));
    QVERIFY(scrim && scrim->isVisible());
    QTest::mouseClick(scrim, Qt::LeftButton, {}, QPoint(5, 5));
    QTRY_VERIFY(!win.chatDock->isVisible());
    QVERIFY(!scrim->isVisible());
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.narrowLayout.gui.moc"
