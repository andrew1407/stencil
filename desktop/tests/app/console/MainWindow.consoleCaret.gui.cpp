// MainWindow GUI e2e — the console prompt's block caret (dialogs/console/ConsoleWindowInput.cpp; browser twin
// ui/console/blockCaret.js): under a skin it is a whole ink cell from the field's left edge, an empty field's too,
// with the letter under it in the ground; the original skin keeps the field's own bar. Shared ground: MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "ConsoleWindow.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"

#include <QLineEdit>

using stencil::gui::ConsoleWindow;
namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // How many of the prompt's first `cols` columns hold the caret's ink anywhere (its letter cuts any one row).
  static int inkColumns(QLineEdit* prompt, const QColor& ink, int cols) {
    const QImage img = prompt->grab().toImage();
    int n = 0;
    for (int x = 0; x < qMin(cols, img.width()); ++x)
      for (int y = 0; y < img.height(); ++y)
        if (QColor(img.pixel(x, y)) == ink) { ++n; break; }
    return n;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() {
    support::setSkin(support::Skin::DEFAULT);
    support::applyWebcoreLook(false);
  }

  void aSkinsCaretIsAWholeCellFromTheLeftEdgeEvenWhenEmpty() {
    support::setSkin(support::Skin::WEBCORE);
    support::applyWebcoreLook(true);   // the skin is its look as well as its word
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.acts.console->trigger();
    ConsoleWindow* console = win.parts.console.consoleWindow();
    QVERIFY(console);
    auto* prompt = console->findChild<QLineEdit*>(QStringLiteral("consolePrompt"));
    QVERIFY(prompt);
    console->activateWindow();
    QApplication::setActiveWindow(console);
    prompt->setFocus();
    QTRY_VERIFY(prompt->hasFocus());
    const QColor ink(0xc0, 0xc0, 0xc0);
    const int cell = QFontMetrics(prompt->font()).horizontalAdvance(QLatin1Char('/'));
    prompt->clear();
    QVERIFY2(inkColumns(prompt, ink, cell + 4) >= cell - 1, "an empty field shows the whole cell, on the hint's first letter");
    prompt->setText(QStringLiteral("Help"));
    prompt->setCursorPosition(0);
    QVERIFY2(inkColumns(prompt, ink, 3) >= 2, "at the start the cell reaches the field's left edge, uncut");
    support::setSkin(support::Skin::DEFAULT);
    support::applyWebcoreLook(false);
    prompt->update();
    QCOMPARE(inkColumns(prompt, ink, cell + 4), 0);   // the original skin: the field's own bar, no cell
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.consoleCaret.gui.moc"
