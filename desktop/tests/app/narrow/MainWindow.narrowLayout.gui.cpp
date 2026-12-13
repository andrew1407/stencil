// MainWindow GUI e2e — the narrow-window steps (app/narrow/NarrowLayout, browser css/animations/responsive.css):
// each step flipping at its exact width both ways at rest, a drag-resize holding it within a few px, a dialog's width
// cap and the chat as a centred modal at 680 (closed by Escape), docking again once wide.
// The points panel stacked under the canvas is MainWindow.narrowPanel.gui.cpp. Shared ground is MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "../../../src/app/narrow/NarrowLayout.hpp"
#include "../../../src/support/narrow/widthSteps.hpp"

#include <QDialog>
#include <tuple>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // A resize at rest: past the drag's settle, so the step is the exact one. A member, for the friend's reach.
  static void resizeTo(stencil::gui::MainWindow& win, int width, int height) {
    win.resize(width, height);
    QTRY_VERIFY(!win.narrow->resizing());
    settleLayout(&win, 60);
  }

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
    QCOMPARE(win.width(), 460);   // the window's own minimum lets it this narrow
    QCOMPARE(shownWidth(300), win.width() - 24);
    QDialog tall(&win);
    tall.resize(300, 900);
    tall.show();
    QCoreApplication::processEvents();
    QVERIFY(tall.height() <= int(win.height() * 0.92));
    QVERIFY(tall.property("narrow460").toBool());
  }

  // The window's step flips exactly at the browser's @media widths, the same way down as back up.
  void theStepsFlipAtTheBrowsersWidthsBothWays() {
    using WS = stencil::support::WidthStep;
    MainWindow win(nullptr, false);
    resizeTo(win, 1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    const std::vector<std::pair<int, WS>> walk{{1200, WS::WIDE}, {961, WS::WIDE}, {960, WS::TABLET}, {681, WS::TABLET},
                                                {680, WS::PHONE}, {461, WS::PHONE}, {460, WS::SMALL}, {461, WS::PHONE},
                                                {681, WS::TABLET}, {960, WS::TABLET}, {961, WS::WIDE}};
    for (const auto& [width, step] : walk) {
      resizeTo(win, width, 760);
      QCOMPARE(win.width(), width);
      QVERIFY2(stencil::support::widthStepOf(&win) == step, qPrintable(QStringLiteral("step at %1").arg(width)));
    }
  }

  // A drag-resize wobbling a few px either side of each step's width holds the step it came in at, then snaps to
  // the exact step once it settles (RESIZE_BAND, RESIZE_SETTLE_MS).
  void aDragHoldsTheStepWithinTheBandThenSnaps() {
    using WS = stencil::support::WidthStep;
    using stencil::gui::NarrowLayout;
    MainWindow win(nullptr, false);
    resizeTo(win, 1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    const int band = NarrowLayout::RESIZE_BAND;
    for (const auto& [edge, wide, narrow] : {std::tuple{960, WS::WIDE, WS::TABLET}, std::tuple{680, WS::TABLET, WS::PHONE},
                                             std::tuple{460, WS::PHONE, WS::SMALL}}) {
      resizeTo(win, edge + 40, 760);
      QVERIFY(stencil::support::widthStepOf(&win) == wide);
      // Inside the band the drag keeps the wide side, both across the edge and back over it.
      for (const int w : {edge + 1, edge, edge - band + 1, edge, edge + 1, edge - band + 1}) {
        win.resize(w, 760);
        QCoreApplication::processEvents();
        QVERIFY(win.narrow->resizing());
        QVERIFY2(stencil::support::widthStepOf(&win) == wide, qPrintable(QStringLiteral("held at %1").arg(w)));
      }
      // At rest the exact step returns.
      QTRY_VERIFY(!win.narrow->resizing());
      QVERIFY2(stencil::support::widthStepOf(&win) == narrow, qPrintable(QStringLiteral("snap at %1").arg(edge)));
      // From the narrow side the drag (its first resize reads exactly, so it starts on that side) keeps the step
      // until a band past the edge, then crosses.
      for (const auto& [w, step] : {std::pair{edge - 2, narrow}, std::pair{edge + 1, narrow},
                                    std::pair{edge + band, narrow}, std::pair{edge - 1, narrow},
                                    std::pair{edge + band + 1, wide}}) {
        win.resize(w, 760);
        QCoreApplication::processEvents();
        QVERIFY2(stencil::support::widthStepOf(&win) == step, qPrintable(QStringLiteral("drag at %1").arg(w)));
      }
      QTRY_VERIFY(!win.narrow->resizing());
      QVERIFY(stencil::support::widthStepOf(&win) == wide);
    }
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

  // Escape typed in the modal chat closes it, as a dialog's does (chat/panel/openState.js phoneModal): the
  // window's Deselect owns Esc too, and two owners of one key in a window let neither fire.
  void escapeInTheModalChatClosesIt() {
    MainWindow win(nullptr, false);
    resizeTo(win, 600, 700);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.acts.chat->setChecked(true);
    settleLayout(&win, 60);
    QVERIFY(win.chatDock->isVisible() && win.chatDock->isFloating());
    win.chatDock->activateWindow();
    QWidget* input = win.chatDock->findChild<QPlainTextEdit*>();
    QVERIFY(input);
    input->setFocus();
    QTRY_VERIFY(input->hasFocus());
    QTest::keyClick(input, Qt::Key_Escape);
    QTRY_VERIFY(!win.chatDock->isVisible());
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.narrowLayout.gui.moc"
