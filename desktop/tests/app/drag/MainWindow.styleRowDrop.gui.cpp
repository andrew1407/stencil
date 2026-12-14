// MainWindow GUI e2e — A Line style row dragged out of its open list onto the canvas (app/drag/ToolbarBuilderRestyle):
// over the canvas every line and the toolbar show the row on a copy, off it both are back, a drop picks the row as a
// click does and restyles every line as one undo step (none when every line wears it already), and a drop elsewhere,
// Escape or a read-only view restyles nothing. STENCIL_DRAG_SHOTS names a folder for the frames.
#include "../../MainWindow.gui.hpp"
#include "iconDragGui.hpp"
#include "iconDrag.hpp"
#include "lineUnion.hpp"
#include <QSignalSpy>

using stencil::core::Line;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  static QPoint canvasMid(const MainWindow& win) { return win.scroll->mapToGlobal(win.scroll->rect().center()); }
  static QPoint offCanvas(const MainWindow& win) {
    return win.tools.headerToolbar->mapToGlobal(QPoint(win.tools.headerToolbar->width() - 30, 12));
  }
  static void shot(MainWindow& win, const char* name) {
    const QString dir = qEnvironmentVariable("STENCIL_DRAG_SHOTS");
    if (dir.isEmpty()) return;
    QDir().mkpath(dir);
    win.grab().save(dir + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
  }
  static void loadWithLines(MainWindow& win, const char* first = "solid", const char* second = "dotted") {
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    Line a, b;
    a.points = {{20, 20}, {160, 60}, {260, 30}};
    b.points = {{40, 140}, {280, 50}};
    for (Line* l : {&a, &b}) l->color = "#e11d48", l->thickness = 6, l->pointSize = 8;
    a.style = first;
    b.style = second;
    win.canvas->commitLines({a, b});
    win.acts.showLines->setChecked(true);
    win.tools.lineStyle->setCurrentIndex(win.tools.lineStyle->findData(QStringLiteral("solid")));   // not a persisted pick
    settleLayout(&win, 150);
  }
  static stencil::gui::SearchComboBox* styleBox(MainWindow& win) {
    return static_cast<stencil::gui::SearchComboBox*>(win.tools.lineStyle);
  }
  static QModelIndex openRow(MainWindow& win, const QString& value) {
    auto* combo = styleBox(win);
    combo->showPopup();
    QListView* list = combo->popupList();
    for (int r = 0; r < list->model()->rowCount(); ++r)
      if (list->model()->index(r, 0).data(Qt::UserRole).toString() == value) return list->model()->index(r, 0);
    return {};
  }
  static QPoint rowCentre(QListView* list, const QModelIndex& idx) {
    return list->viewport()->mapToGlobal(list->visualRect(idx).center());
  }
  static QStringList styles(const MainWindow& win) {
    QStringList out;
    for (const Line& l : win.canvas->getLines()) out << QString::fromStdString(l.style);
    return out;
  }
  // Pressed on the Dashed row and carried over the canvas.
  static QWidget* carryDashed(MainWindow& win) {
    const QModelIndex dashed = openRow(win, QStringLiteral("dashed"));
    QListView* list = styleBox(win)->popupList();
    iconMouse(list->viewport(), QEvent::MouseButtonPress, rowCentre(list, dashed));
    iconMouse(list->viewport(), QEvent::MouseMove, canvasMid(win));
    return list->viewport();
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void overTheCanvasEveryLineAndTheToolbarShowTheRowAndComeBackOff() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    auto* combo = styleBox(win);
    const stencil::core::Lines before = win.canvas->getLines();
    const int steps = win.canvas->historySize();
    QSignalSpy changed(win.canvas, &stencil::gui::CanvasWidget::changed);
    const QImage was = win.canvas->grab().toImage();
    shot(win, "style-0-before");
    QWidget* port = carryDashed(win);
    QVERIFY2(win.canvas->previewingEdit(), "every line shows the row on a copy");
    QVERIFY2(win.canvas->grab().toImage() != was, "the picture shows it");
    QCOMPARE(combo->currentText(), QStringLiteral("Dashed"));
    QVERIFY2(combo->popupWindow()->isVisible(), "the list stays open through the drag");
    QVERIFY2(stencil::model::sameLines(win.canvas->getLines(), before), "the real lines are untouched");
    shot(win, "style-1-preview");
    iconMouse(port, QEvent::MouseMove, offCanvas(win));
    QVERIFY(!win.canvas->previewingEdit());
    QCOMPARE(combo->currentData().toString(), QStringLiteral("solid"));
    QCOMPARE(win.settings.defaultStyle, QStringLiteral("solid"));
    QCOMPARE(win.canvas->grab().toImage(), was);
    shot(win, "style-2-reverted");
    iconMouse(port, QEvent::MouseButtonRelease, offCanvas(win));
    QApplication::processEvents();
    QVERIFY2(combo->popupWindow()->isVisible(), "released elsewhere, the list stays open");
    QVERIFY(win.canvas->historySize() == steps && changed.isEmpty());
    combo->hidePopup();
  }

  void droppedOnTheCanvasItIsPickedAndEveryLineRestyledInOneStep() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    auto* combo = styleBox(win);
    const int steps = win.canvas->historySize();
    QWidget* port = carryDashed(win);
    iconMouse(port, QEvent::MouseButtonRelease, canvasMid(win));
    QTRY_COMPARE(win.settings.defaultStyle, QStringLiteral("dashed"));
    QCOMPARE(combo->currentData().toString(), QStringLiteral("dashed"));
    QTRY_VERIFY(!combo->popupWindow()->isVisible());
    QCOMPARE(styles(win), QStringList({"dashed", "dashed"}));
    QCOMPARE(win.canvas->historySize(), steps + 1);
    shot(win, "style-3-applied");
    win.acts.undo->trigger();
    QCOMPARE(styles(win), QStringList({"solid", "dotted"}));   // one undo puts both back
  }

  void droppedWhenEveryLineWearsItOnlyThePickHappens() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win, "dashed", "dashed");
    QCOMPARE(win.settings.defaultStyle, QStringLiteral("solid"));
    const int steps = win.canvas->historySize();
    QWidget* port = carryDashed(win);
    iconMouse(port, QEvent::MouseButtonRelease, canvasMid(win));
    QTRY_COMPARE(win.settings.defaultStyle, QStringLiteral("dashed"));
    QTRY_VERIFY(!styleBox(win)->popupWindow()->isVisible());
    QCOMPARE(win.canvas->historySize(), steps);
  }

  void escapeRestylesNothingAndLeavesTheListOpen() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    auto* combo = styleBox(win);
    const int steps = win.canvas->historySize();
    QWidget* port = carryDashed(win);
    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(port, &esc);
    QTRY_VERIFY(!win.canvas->previewingEdit());
    QCOMPARE(combo->currentData().toString(), QStringLiteral("solid"));
    QCOMPARE(styles(win), QStringList({"solid", "dotted"}));
    QCOMPARE(win.canvas->historySize(), steps);
    combo->hidePopup();
  }

  void aReadOnlyViewTakesThePickButRestylesNoLine() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    win.canvas->setViewOnly(true);
    const int steps = win.canvas->historySize();
    QWidget* port = carryDashed(win);
    iconMouse(port, QEvent::MouseButtonRelease, canvasMid(win));
    QTRY_COMPARE(win.settings.defaultStyle, QStringLiteral("dashed"));
    QTRY_VERIFY(!styleBox(win)->popupWindow()->isVisible());
    QCOMPARE(styles(win), QStringList({"solid", "dotted"}));
    QCOMPARE(win.canvas->historySize(), steps);
    win.canvas->setViewOnly(false);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.styleRowDrop.gui.moc"
