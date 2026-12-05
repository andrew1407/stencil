// MainWindow GUI e2e — where the chat opens (browser geometry.js openingDock, dock.js fitOpening): on top in a window
// narrower than tall, else on the left, read at every open until the user places the dock in this session.
#include "../../MainWindow.gui.hpp"
#include "ChatDock.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static Qt::DockWidgetArea openAt(MainWindow& win, QAction* chat, QDockWidget* dock, int width, int height) {
    if (chat->isChecked()) chat->setChecked(false);
    QTest::qWait(60);
    win.resize(width, height);
    QTest::qWait(120);
    chat->setChecked(true);
    QTest::qWait(200);
    return dock->isVisible() ? win.dockWidgetArea(dock) : Qt::NoDockWidgetArea;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aPortraitWindowOpensTheChatOnTop() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1300, 820);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    auto* chat = win.findChild<QAction*>("actChat");
    auto* dock = win.findChild<QDockWidget*>("llmChatDock");
    QVERIFY(chat && dock);
    const int narrowest = std::max(win.minimumSizeHint().width(), 900);   // past the narrow layout's modal chat
    QCOMPARE(openAt(win, chat, dock, narrowest, narrowest + 300), Qt::TopDockWidgetArea);
    QVERIFY(win.width() < win.height());
    QCOMPARE(openAt(win, chat, dock, 1300, 820), Qt::LeftDockWidgetArea);   // turned between opens: read again
    QCOMPARE(openAt(win, chat, dock, narrowest, narrowest + 300), Qt::TopDockWidgetArea);
  }

  // A side the user chose sticks for the session, whatever shape the window takes after.
  void aPlacedChatKeepsItsSide() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1300, 820);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    auto* chat = win.findChild<QAction*>("actChat");
    auto* dock = win.findChild<stencil::gui::ChatDock*>("llmChatDock");
    QVERIFY(chat && dock);
    QCOMPARE(openAt(win, chat, dock, 1300, 820), Qt::LeftDockWidgetArea);
    emit dock->dockRequested(Qt::RightDockWidgetArea);
    QTRY_COMPARE(win.dockWidgetArea(dock), Qt::RightDockWidgetArea);
    const int narrowest = std::max(win.minimumSizeHint().width(), 900);   // past the narrow layout's modal chat
    QCOMPARE(openAt(win, chat, dock, narrowest, narrowest + 300), Qt::RightDockWidgetArea);
    QCOMPARE(openAt(win, chat, dock, 1300, 820), Qt::RightDockWidgetArea);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.chatDockOpening.gui.moc"
