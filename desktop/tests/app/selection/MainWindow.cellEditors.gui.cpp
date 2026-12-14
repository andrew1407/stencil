// MainWindow GUI e2e — the in-place editors of the Lines table's numbers and name and of the Points table's px
// cells (app/selection/linesTableParts.hpp, selectionPanelParts.hpp): each opens inside its cell showing the value
// it edits, the row keeping its height and every column its width (browser css/layout/coord/rows.css td > input).
#include "../../MainWindow.gui.hpp"
#include <QLineEdit>
#include <QTabWidget>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  struct Grid {
    QList<int> widths;
    int rowHeight = 0;
  };
  static Grid gridOf(QTableWidget* t, int row) {
    Grid g{{}, t->rowHeight(row)};
    for (int c = 0; c < t->columnCount(); ++c) g.widths << t->columnWidth(c);
    return g;
  }
  // The text box of an editor's line edit holds the whole value at the font's height, and paints it.
  static bool showsText(QLineEdit* edit, const QString& text) {
    if (!edit || edit->text() != text) return false;
    const QRect box = edit->contentsRect().marginsRemoved(edit->textMargins());
    if (box.height() < edit->fontMetrics().height() - 2 || box.width() < edit->fontMetrics().horizontalAdvance(text))
      return false;
    const QImage face = edit->grab().toImage();
    const int ground = face.pixelColor(face.width() / 2, 1).lightness();
    for (int y = box.top() + 2; y < box.bottom() - 2; ++y)
      for (int x = box.left() + 2; x < box.right() - 2; ++x)
        if (std::abs(face.pixelColor(x, y).lightness() - ground) > 80) return true;   // the digits' ink
    return false;
  }
  // Opened on (row, col): inside its cell, the grid unmoved, the value shown.
  static void opensInPlace(QTableWidget* t, int row, int col, const QString& value) {
    const Grid before = gridOf(t, row);
    const QRect cell = t->visualRect(t->model()->index(row, col));
    t->editItem(t->item(row, col));
    QApplication::processEvents();
    QWidget* editor = t->indexWidget(t->model()->index(row, col));
    QVERIFY2(editor && editor->isVisible(), "the editor opened");
    QLineEdit* edit = qobject_cast<QLineEdit*>(editor) ? qobject_cast<QLineEdit*>(editor) : editor->findChild<QLineEdit*>();
    const QString dir = qEnvironmentVariable("STENCIL_DRAG_SHOTS");
    if (!dir.isEmpty()) t->window()->grab().save(dir + QStringLiteral("/cell-editor-%1-%2.png").arg(t->objectName()).arg(col));
    QVERIFY2(cell.contains(editor->geometry()), "inside its cell");
    QCOMPARE(gridOf(t, row).rowHeight, before.rowHeight);
    QCOMPARE(gridOf(t, row).widths, before.widths);
    QVERIFY2(showsText(edit, value), qPrintable(QStringLiteral("it shows %1 whole").arg(value)));
    QTest::keyClick(edit ? static_cast<QWidget*>(edit) : editor, Qt::Key_Escape);
    QTRY_VERIFY(!t->indexWidget(t->model()->index(row, col)));
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void theLinesEditorsOpenShowingTheirValue() {
    MainWindow win(nullptr, false);
    QVERIFY(openLoaded(win));
    stencil::core::Line a;
    a.points = {{20, 20}, {80, 60}, {140, 30}};
    a.thickness = 12, a.pointSize = 340;
    win.canvas->commitLines({a});
    win.selPanel->show();
    win.selPanel->findChild<QTabWidget*>()->setCurrentIndex(1);
    settleLayout(&win, 150);
    QTableWidget* t = win.selPanel->linesTable();
    QVERIFY(t->isVisible());
    opensInPlace(t, 0, 3, QStringLiteral("12"));    // thickness (selectionPanelParts.hpp LCOL_THICK)
    opensInPlace(t, 0, 5, QStringLiteral("340"));   // point size
  }

  void thePointsEditorOpensShowingItsValue() {
    MainWindow win(nullptr, false);
    QVERIFY(openLoaded(win));
    stencil::core::Line a;
    a.points = {{120, 345}, {80, 60}};
    win.canvas->commitLines({a});
    win.canvas->selectLineByIndex(0);
    win.selPanel->show();
    win.selPanel->findChild<QTabWidget*>()->setCurrentIndex(0);
    settleLayout(&win, 150);
    auto* t = win.findChild<QTableWidget*>("pointsTable");
    QVERIFY(t && t->isVisible() && t->rowCount() >= 1);
    opensInPlace(t, 0, 1, t->item(0, 1)->text());   // px x (COL_X)
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.cellEditors.gui.moc"
