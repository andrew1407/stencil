// MainWindow GUI e2e — A spin box's value keeps the browser's inner padding off its left border (11px with the
// border, every platform under the one Fusion style), and gives back what a narrow field needs so its longest value
// never clips. Browser twin: css/layout/shell.css input padding. The insets are support/control/numericInput.cpp.
#include "../../MainWindow.gui.hpp"
#include "../../../src/support/skin/SkinLookStrategy.hpp"
#include <QLineEdit>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  static QLineEdit* editOf(QAbstractSpinBox* s) { return s->findChild<QLineEdit*>(QStringLiteral("qt_spinbox_lineedit")); }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aToolbarValueSitsOffTheBorder() {
    MainWindow win(nullptr, false);
    win.resize(1400, 860);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QTRY_COMPARE(editOf(win.tools.lineThickness)->textMargins().left(), stencil::support::skinTraits().fieldTextMarginPx);
    QVERIFY2(stencil::support::skinTraits().fieldTextMarginPx >= 10, "the value sat against the border (user report)");
  }

  void aNarrowFieldGivesBackWhatItsLongestValueNeeds() {
    MainWindow win(nullptr, false);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    auto* spin = new QSpinBox(&win);
    spin->setRange(0, 99999);
    spin->setFixedWidth(200);
    spin->show();
    QLineEdit* edit = editOf(spin);
    QTRY_COMPARE(edit->textMargins().left(), stencil::support::skinTraits().fieldTextMarginPx);
    // About 5px spare beside the longest value: the margin is that spare, not the skin's 11.
    const int need = edit->fontMetrics().horizontalAdvance(QStringLiteral("99999"));
    spin->setFixedWidth(spin->width() - edit->width() + need + 4 + 5);
    QTRY_COMPARE(edit->textMargins().left(), edit->width() - need - 4);
    QVERIFY2(edit->textMargins().left() < stencil::support::skinTraits().fieldTextMarginPx, "the margin did not give way");
    spin->setFixedWidth(160);
    QTRY_COMPARE(edit->textMargins().left(), stencil::support::skinTraits().fieldTextMarginPx);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.spinInsets.gui.moc"
