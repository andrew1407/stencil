// MainWindow GUI e2e — closing and quitting: Ctrl+W (Cmd+W on macOS) closes the window in front, the last
// one leaving none open (where main()'s quit rule ends the app), and closes a modal dialog in front instead;
// Ctrl+Q and File ▸ Quit close every window; the quit key is recognised on every platform.
#include "../../MainWindow.gui.hpp"
#include "SiblingWindows.hpp"

#include <QDialog>
#include <QKeyEvent>

using namespace stencil::gui;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void closeKeyClosesTheWindowInFrontAndTheLastOneEndsTheApp() {
    MainWindow a(nullptr, false), b(nullptr, false);
    a.show();
    b.show();
    QVERIFY(QTest::qWaitForWindowExposed(&a) && QTest::qWaitForWindowExposed(&b));
    QCOMPARE(a.acts.closeWindow->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_W));
    a.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&a));
    QTest::keyClick(&a, Qt::Key_W, Qt::ControlModifier);
    QTRY_VERIFY(!a.isVisible());
    QVERIFY2(b.isVisible(), "only the window in front closed");
    QTRY_COMPARE(SiblingWindows::openCount(), 1);
    b.acts.closeWindow->trigger();
    QTRY_VERIFY(!b.isVisible());
    QTRY_COMPARE(SiblingWindows::openCount(), 0);   // main() turns the quit rule on: there the app would end
  }

  void closeKeyClosesAModalDialogInFront() {
    MainWindow win(nullptr, false);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QDialog dialog(&win);
    dialog.setModal(true);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    const QKeyEvent ctrlW(QEvent::KeyPress, Qt::Key_W, Qt::ControlModifier);
    const QKeyEvent ctrlQ(QEvent::KeyPress, Qt::Key_Q, Qt::ControlModifier);
    QVERIFY(!SiblingWindows::closedDialogOn(&ctrlQ) && dialog.isVisible());
    QVERIFY(SiblingWindows::closedDialogOn(&ctrlW));
    QTRY_VERIFY(!dialog.isVisible());
    QVERIFY2(win.isVisible(), "the window under it stays");
    QVERIFY2(!SiblingWindows::closedDialogOn(&ctrlW), "with no dialog in front the key is the window's own");
  }

  void quitKeyClosesEveryWindow() {
    MainWindow a(nullptr, false), b(nullptr, false);
    a.show();
    b.show();
    QVERIFY(QTest::qWaitForWindowExposed(&a) && QTest::qWaitForWindowExposed(&b));
    QVERIFY(SiblingWindows::openCount() >= 2);
    a.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&a));
    QTest::keyClick(&a, Qt::Key_Q, Qt::ControlModifier);
    QTRY_VERIFY2(!a.isVisible() && !b.isVisible(), "the quit key closed both windows, not only the focused one");
    QTRY_COMPARE(SiblingWindows::openCount(), 0);
  }

  void quitMenuItemClosesEveryWindow() {
    MainWindow a(nullptr, false), b(nullptr, false);
    a.show();
    b.show();
    QVERIFY(QTest::qWaitForWindowExposed(&a) && QTest::qWaitForWindowExposed(&b));
    QCOMPARE(a.acts.quit->menuRole(), QAction::QuitRole);   // macOS files it under the app menu as Quit
    a.acts.quit->trigger();
    QTRY_VERIFY(!a.isVisible() && !b.isVisible());
  }

  void quitKeyIsRecognisedOnEveryPlatform() {
    const QKeyEvent ctrlQ(QEvent::KeyPress, Qt::Key_Q, Qt::ControlModifier);
    const QKeyEvent ctrlW(QEvent::KeyPress, Qt::Key_W, Qt::ControlModifier);
    const QKeyEvent plainQ(QEvent::KeyPress, Qt::Key_Q, Qt::NoModifier);
    QVERIFY(SiblingWindows::isQuitKey(&ctrlQ));
    QVERIFY(!SiblingWindows::isQuitKey(&ctrlW));
    QVERIFY(!SiblingWindows::isQuitKey(&plainQ));
    QVERIFY(!SiblingWindows::isQuitKey(nullptr));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.quit.gui.moc"
