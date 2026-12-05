// MainWindow GUI e2e — the narrow-window steps (app/narrow/NarrowLayout, browser css/animations/responsive.css):
// a dialog's width cap and the chat as a centred modal at 680, docking again once wide. The points panel stacked
// under the canvas is MainWindow.narrowPanel.gui.cpp. Shared ground is MainWindow.gui.hpp.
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

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.narrowLayout.gui.moc"
