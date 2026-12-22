// MainWindow GUI e2e — the console types a reply in row by row (browser twin ui/console/view.js): only the rows already
// begun are in the scrollback, so the view follows the typing; rows still waiting took their height and scrolled it to a
// blank foot while the text ran above, out of sight (user report). Shared ground: MainWindow.gui.hpp.
#include "../../MainWindowSkin.gui.hpp"
#include "ConsoleWindow.hpp"

#include <QLabel>
#include <QLineEdit>
#include <QTextEdit>
#include <QScrollBar>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aReplyTypesInRowByRowWithTheViewOnIt() {
    const auto motion = withMotion();
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    win.acts.console->trigger();
    stencil::gui::ConsoleWindow* console = win.parts.console.consoleWindow();
    QVERIFY(console);
    auto* prompt = console->findChild<QLineEdit*>(QStringLiteral("consolePrompt"));
    auto* out = console->findChild<QTextEdit*>(QStringLiteral("consoleOutput"));
    QVERIFY(prompt && out);
    QTRY_VERIFY(console->scrollbackLines().size() > 0);
    const int before = int(console->scrollbackLines().size());
    prompt->setText(QStringLiteral("/help"));
    QTest::keyClick(prompt, Qt::Key_Return);
    QTest::qWait(200);
    const int all = int(console->scrollbackLines().size());
    QVERIFY2(all - before > 20, "the help is queued whole");
    QVERIFY2(out->document()->blockCount() < all, "rows not yet begun are not in the view");
    QTRY_COMPARE_WITH_TIMEOUT(out->document()->blockCount(), all, 15000);
    QCOMPARE(out->verticalScrollBar()->value(), out->verticalScrollBar()->maximum());
    console->close();
  }

  // window.css .console-modal: min(70vh, 560) tall, its title in the skin's face and case, not the terminal's (user report).
  void theWindowIsTheBrowsersShapeUnderTheSkinsTitle() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 900);
    QVERIFY(shown(win));
    win.parts.theme.toggleDestiny();
    win.acts.console->trigger();
    stencil::gui::ConsoleWindow* console = win.parts.console.consoleWindow();
    QVERIFY(console);
    QTest::qWait(100);
    QTRY_VERIFY2(console->height() >= win.height() * 7 / 10 - 1 || console->height() == 560, qPrintable(QString::number(console->height())));
    const QFont title = console->findChild<QLabel*>(QStringLiteral("modalTitle"))->font();
    QCOMPARE(title.capitalization(), QFont::AllUppercase);
    QVERIFY2(QFontInfo(title).family() != QLatin1String("Menlo"), qPrintable(QFontInfo(title).family()));
    console->close();
    win.parts.theme.toggleDestiny();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.consoleReveal.gui.moc"
