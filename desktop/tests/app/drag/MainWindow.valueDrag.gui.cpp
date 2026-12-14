// MainWindow GUI e2e — a thickness or a point size dragged between the toolbar's fields, the Lines table's number
// cells and titles and the canvas (support/drag/sizeDrag, app/drag/ToolbarBuilderValueDrags): hovered, a spot shows
// the number and the canvas the result, leaving puts both back, a drop is one undo step clamped to the target's
// LIMITS, and a spot already at the number is lit but takes nothing. STENCIL_DRAG_SHOTS names a folder for frames.
#include "../../MainWindow.gui.hpp"
#include "valueDragGui.hpp"
#include "../../../src/support/control/lineLimits.hpp"
#include "lineUnion.hpp"
#include <QSignalSpy>

using stencil::core::Lines;

class MainWindowGuiTest : public QObject {
  Q_OBJECT
  VALUE_DRAG_HELPERS

  static double thick(const MainWindow& win, int i) { return win.canvas->getLines()[i].thickness; }
  static double dots(const MainWindow& win, int i) { return win.canvas->getLines()[i].pointSize; }
  static QImage picture(MainWindow& win) { return win.canvas->grab().toImage(); }

  // Over `at` the spot previews on a copy, off it all is back to the pixel, and a drop there is one step.
  static void previewRevertApply(MainWindow& win, QWidget* source, const QPoint& at, QWidget* glow,
                                 const char* shot = "") {
    const Lines before = win.canvas->getLines();
    const int steps = win.canvas->historySize();
    QSignalSpy changed(win.canvas, &stencil::gui::CanvasWidget::changed);
    const QImage was = picture(win);
    QVERIFY2(litNow(glow), "the spot is lit while the drag is live");
    iconMouse(source, QEvent::MouseMove, at);
    QVERIFY2(win.canvas->previewingEdit() && picture(win) != was, "hovered, the canvas shows the result");
    if (*shot) shotTo(win, shot);
    QVERIFY2(stencil::model::sameLines(win.canvas->getLines(), before) && changed.isEmpty(), "on a copy only");
    iconMouse(source, QEvent::MouseMove, offTargets(win));
    QVERIFY(!win.canvas->previewingEdit());
    QVERIFY2(picture(win) == was, "left, the picture is back to the pixel");
    iconMouse(source, QEvent::MouseMove, at);
    dropIcon(source, at);
    QTRY_COMPARE(win.canvas->historySize(), steps + 1);
    QVERIFY(!win.canvas->previewingEdit() && !litNow(glow));
    QCOMPARE(changed.count(), 1);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void theToolbarThicknessOntoTheCanvasThicknessesEveryLine() {
    MainWindow win(nullptr, false);
    QVERIFY(seedLines(win));
    win.tools.lineThickness->setValue(9);
    liftField(win.tools.lineThickness, win);
    previewRevertApply(win, fieldOf(win.tools.lineThickness), canvasMid(win), win.scroll, "value-thickness-onto-canvas");
    QCOMPARE(thick(win, 0), 9.0);
    QCOMPARE(thick(win, 1), 9.0);
    QCOMPARE(dots(win, 0), 6.0);   // as thickness: the source's own kind
    win.acts.undo->trigger();
    QCOMPARE(thick(win, 0), 3.0);
  }

  void aToolbarFieldOntoTheOtherShowsThenSetsItsDefault() {
    MainWindow win(nullptr, false);
    QVERIFY(seedLines(win));
    win.tools.lineThickness->setValue(9);
    win.tools.pointSize->setValue(4);
    const int steps = win.canvas->historySize();
    liftField(win.tools.lineThickness, win);
    QVERIFY(litNow(win.tools.pointSize));
    iconMouse(fieldOf(win.tools.lineThickness), QEvent::MouseMove, iconCentre(win.tools.pointSize));
    QCOMPARE(win.tools.pointSize->value(), 9);
    QCOMPARE(win.settings.defaultPointSize, 4.0);   // shown, not set
    iconMouse(fieldOf(win.tools.lineThickness), QEvent::MouseMove, offTargets(win));
    QCOMPARE(win.tools.pointSize->value(), 4);
    dropIcon(fieldOf(win.tools.lineThickness), offTargets(win));
    QCOMPARE(win.settings.defaultPointSize, 4.0);
    dragIcon(fieldOf(win.tools.lineThickness), iconCentre(win.tools.pointSize), iconCentre(win.tools.pointSize));
    QTRY_COMPARE(win.settings.defaultPointSize, 9.0);
    QCOMPARE(win.canvas->historySize(), steps);   // a default, as typing it: no step
    // The two run to one max now: a large point size lands on the thickness field as it is.
    QCOMPARE(stencil::support::lineLimits::table().pointMax, stencil::support::lineLimits::table().thickMax);
    win.tools.pointSize->setValue(300);
    dragIcon(fieldOf(win.tools.pointSize), iconCentre(win.tools.lineThickness), iconCentre(win.tools.lineThickness));
    QTRY_COMPARE(win.tools.lineThickness->value(), 300);
  }

  void aRowsPointSizeOntoAnotherRowsThicknessCell() {
    MainWindow win(nullptr, false);
    QVERIFY(seedLines(win));
    QTableWidget* t = linesOf(win);
    liftCell(win, 0, SIZE_COL);
    iconMouse(portOf(win), QEvent::MouseMove, cellAt(t, 1, THICK_COL));
    QCOMPARE(t->item(1, THICK_COL)->data(Qt::EditRole).toInt(), 6);
    QVERIFY(win.canvas->previewingEdit());
    shotTo(win, "value-row-size-onto-thickness-cell");
    iconMouse(portOf(win), QEvent::MouseMove, offTargets(win));
    QCOMPARE(t->item(1, THICK_COL)->data(Qt::EditRole).toInt(), 5);
    QVERIFY(!win.canvas->previewingEdit());
    const int steps = win.canvas->historySize();
    iconMouse(portOf(win), QEvent::MouseMove, cellAt(t, 1, THICK_COL));
    dropIcon(portOf(win), cellAt(t, 1, THICK_COL));
    QTRY_COMPARE(thick(win, 1), 6.0);
    QCOMPARE(win.canvas->historySize(), steps + 1);
    QCOMPARE(thick(win, 0), 3.0);
    win.acts.undo->trigger();
    QCOMPARE(thick(win, 1), 5.0);
  }

  void theTitlesTakeTheirOwnKindWhicheverWasDragged() {
    MainWindow win(nullptr, false);
    QVERIFY(seedLines(win));
    win.tools.lineThickness->setValue(9);
    liftField(win.tools.lineThickness, win);
    previewRevertApply(win, fieldOf(win.tools.lineThickness), headAt(win, true), headZone(win, true),
                       "value-thickness-onto-point-title");
    QCOMPARE(dots(win, 0), 9.0);
    QCOMPARE(dots(win, 1), 9.0);
    QCOMPARE(thick(win, 0), 3.0);
    // A row's large point size onto the "Line" title: every thickness takes it (pointMax == thickMax).
    win.canvas->setSelectedLinePointSize(300, 0);
    settleLayout(&win, 50);
    liftCell(win, 0, SIZE_COL);
    previewRevertApply(win, portOf(win), headAt(win, false), headZone(win, false));
    const double max = 300;
    QCOMPARE(thick(win, 0), max);
    QCOMPARE(thick(win, 1), max);
  }

  void aSpotAlreadyAtTheNumberIsLitAndTakesNothing() {
    MainWindow win(nullptr, false);
    QVERIFY(seedLines(win));
    win.canvas->commitLines([&] { Lines l = win.canvas->getLines(); for (auto& x : l) x.thickness = 3; return l; }());
    settleLayout(&win, 50);
    win.tools.lineThickness->setValue(3);
    liftField(win.tools.lineThickness, win);
    QVERIFY2(litNow(win.scroll) && litNow(headZone(win, false)), "every line is at 3 already, and still a target");
    QVERIFY2(litNow(headZone(win, true)), "…as its points are");
    const int steps = win.canvas->historySize();
    QSignalSpy changes(win.canvas, &CanvasWidget::changed), picks(win.canvas, &CanvasWidget::selectionChanged);
    dropIcon(fieldOf(win.tools.lineThickness), canvasMid(win));
    QCOMPARE(win.canvas->historySize(), steps);   // a drop at the number every line has: no change, no step
    QVERIFY(changes.isEmpty() && picks.isEmpty());
    QVERIFY(!litNow(headZone(win, true)));
  }

  void elsewhereEscapeOrAReadOnlyViewChangeNothing() {
    MainWindow win(nullptr, false);
    QVERIFY(seedLines(win));
    win.tools.lineThickness->setValue(9);
    const Lines before = win.canvas->getLines();
    const int steps = win.canvas->historySize();
    QWidget* src = fieldOf(win.tools.lineThickness);
    dragIcon(src, canvasMid(win), offTargets(win));
    dragIcon(src, canvasMid(win), iconCentre(src));
    liftField(win.tools.lineThickness, win);
    iconMouse(src, QEvent::MouseMove, canvasMid(win));
    QVERIFY(win.canvas->previewingEdit());
    escapeIn(win);
    QTRY_VERIFY(!win.canvas->previewingEdit());
    iconMouse(src, QEvent::MouseButtonRelease, canvasMid(win));
    QApplication::processEvents();
    QVERIFY(!litNow(win.scroll));
    QVERIFY(stencil::model::sameLines(win.canvas->getLines(), before) && win.canvas->historySize() == steps);
    win.canvas->setCompareMode(QStringLiteral("vertical"));
    liftField(win.tools.lineThickness, win);
    QVERIFY2(!litNow(win.scroll) && !litNow(headZone(win, false)), "a compare view takes no line edit");
    QVERIFY2(litNow(win.tools.pointSize), "…the other toolbar field is still a default");
    dropIcon(src, canvasMid(win));
    win.canvas->setCompareMode(QStringLiteral("none"));
    QVERIFY(stencil::model::sameLines(win.canvas->getLines(), before));
  }

  void aDoubleClickStillEditsTheNumberCell() {
    MainWindow win(nullptr, false);
    QVERIFY(seedLines(win));
    QTableWidget* t = linesOf(win);
    const QPoint at = cellAt(t, 0, THICK_COL);
    for (QEvent::Type type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease, QEvent::MouseButtonDblClick,
                              QEvent::MouseButtonRelease})
      iconMouse(portOf(win), type, at);
    QTRY_VERIFY(t->findChild<QSpinBox*>() && t->findChild<QSpinBox*>()->isVisible());
    QCOMPARE(t->findChild<QSpinBox*>()->value(), 3);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.valueDrag.gui.moc"
