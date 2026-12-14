// MainWindow GUI e2e — The toolbar's line and point colour chips dragged onto the canvas (support/drag/colorDrag's
// area, app/drag/ToolbarBuilderRestyle): the canvas is lit only while some line does not wear the colour, over it
// every line shows it on a copy, off it the picture is back to the pixel, and a drop there is one undo step.
// STENCIL_DRAG_SHOTS names a folder for the before/preview/reverted/applied frames.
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
  static bool lit(const MainWindow& win) { return win.scroll->property(stencil::support::DROP_TARGET_PROPERTY).toBool(); }
  static QImage picture(MainWindow& win) { return win.canvas->grab().toImage(); }
  // Line a's points follow it (''), line b's are its own green.
  static void loadWithLines(MainWindow& win) {
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    Line a, b;
    a.points = {{20, 20}, {80, 60}, {140, 30}};
    b.points = {{40, 120}, {200, 40}};
    for (Line* l : {&a, &b}) l->color = "#e11d48", l->thickness = 6, l->pointSize = 8;
    b.pointColor = "#22c55e";
    win.canvas->commitLines({a, b});
    win.acts.showPoints->setChecked(true);
    win.acts.showLines->setChecked(true);
    settleLayout(&win, 150);
  }
  static void toolbarColors(MainWindow& win, const char* line, const char* point) {
    // Set as a pick leaves them, without applySettings pinning '' points to the line colour they had.
    win.settings.defaultColor = QString::fromLatin1(line);
    win.settings.defaultPointColor = QString::fromLatin1(point);
    win.tools.lineColorValue = QColor(line);
    win.updateColorSwatch(win.tools.lineColorBtn, QColor(line));
    win.updateColorSwatch(win.tools.pointColorBtn, QColor(*point ? point : line));
  }
  static std::string colorOf(const MainWindow& win, int i) { return win.canvas->getLines()[i].color; }
  static std::string pointsOf(const MainWindow& win, int i) { return win.canvas->getLines()[i].pointColor; }

  // Carried over the canvas: lit, previewed on a copy, put back to the pixel off it, applied once on the drop.
  static void previewRevertApply(MainWindow& win, QWidget* chip, const char* name) {
    const stencil::core::Lines before = win.canvas->getLines();
    const int steps = win.canvas->historySize();
    QSignalSpy changed(win.canvas, &stencil::gui::CanvasWidget::changed);
    const QImage was = picture(win);
    shot(win, qPrintable(QString("%1-0-before").arg(name)));
    liftIcon(chip);
    QVERIFY2(lit(win), "some line differs: the canvas is a target");
    iconMouse(chip, QEvent::MouseMove, canvasMid(win));
    QVERIFY2(win.canvas->previewingEdit(), "over the canvas the lines wear the colour");
    QVERIFY2(picture(win) != was, "…and the picture shows it");
    QVERIFY2(stencil::model::sameLines(win.canvas->getLines(), before) && win.canvas->historySize() == steps && changed.isEmpty(),
             "on a copy: no step, no change, nothing saved or sent");
    shot(win, qPrintable(QString("%1-1-preview").arg(name)));
    iconMouse(chip, QEvent::MouseMove, offCanvas(win));
    QVERIFY(!win.canvas->previewingEdit());
    QVERIFY2(picture(win) == was, "off the canvas the picture is back to the pixel");
    shot(win, qPrintable(QString("%1-2-reverted").arg(name)));
    iconMouse(chip, QEvent::MouseMove, canvasMid(win));
    dropIcon(chip, canvasMid(win));
    QTRY_COMPARE(win.canvas->historySize(), steps + 1);
    QVERIFY(!win.canvas->previewingEdit() && !lit(win));
    QCOMPARE(changed.count(), 1);
    shot(win, qPrintable(QString("%1-3-applied").arg(name)));
  }

  // A view that takes no line edit: the canvas is no target, a drop there changes nothing.
  static void notLit(MainWindow& win, QWidget* chip, const char* why) {
    const stencil::core::Lines before = win.canvas->getLines();
    const int steps = win.canvas->historySize();
    liftIcon(chip);
    QVERIFY2(!lit(win), why);
    dropIcon(chip, canvasMid(win));
    QVERIFY2(stencil::model::sameLines(win.canvas->getLines(), before) && win.canvas->historySize() == steps, why);
  }

  // With every line already wearing the colour the canvas still lights, and a drop there changes nothing.
  static void sameValueLit(MainWindow& win, QWidget* chip, const char* why) {
    const stencil::core::Lines before = win.canvas->getLines();
    const int steps = win.canvas->historySize();
    QSignalSpy changes(win.canvas, &CanvasWidget::changed), picks(win.canvas, &CanvasWidget::selectionChanged);
    liftIcon(chip);
    QVERIFY2(lit(win), why);
    iconMouse(chip, QEvent::MouseMove, canvasMid(win));
    dropIcon(chip, canvasMid(win));
    QVERIFY2(stencil::model::sameLines(win.canvas->getLines(), before) && win.canvas->historySize() == steps, why);
    QVERIFY2(changes.isEmpty() && picks.isEmpty(), "no change signal, so no save, and no line selected");
    QVERIFY(!win.canvas->previewingEdit() && !lit(win));
    QTest::qWait(400);   // past the chip's double-click window
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aRowChipAlreadyWearingTheColourIsKept() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    toolbarColors(win, "#e11d48", "");
    win.selPanel->show();
    if (auto* tabs = win.selPanel->findChild<QTabWidget*>()) tabs->setCurrentIndex(1);   // the Lines tab
    win.canvas->selectLineByIndex(0);
    settleLayout(&win, 150);
    QWidget* chip = win.selPanel->lineSwatchCell(1)->findChild<QWidget*>(QStringLiteral("linesSwatch"));
    QVERIFY(chip && chip->isVisible());
    const int steps = win.canvas->historySize();
    QSignalSpy changes(win.canvas, &CanvasWidget::changed), picks(win.canvas, &CanvasWidget::selectionChanged);
    liftIcon(win.tools.lineColorBtn);
    dropIcon(win.tools.lineColorBtn, chip->mapToGlobal(chip->rect().center()));
    QCOMPARE(win.canvas->historySize(), steps);
    QCOMPARE(win.canvas->getSelectedLineIdx(), 0);   // line b's colour already: not selected, not stepped
    QVERIFY(changes.isEmpty() && picks.isEmpty());
    QTest::qWait(400);
    toolbarColors(win, "#2563eb", "");   // the same drop, a colour line b lacks: it takes it, so the drop hit its chip
    liftIcon(win.tools.lineColorBtn);
    dropIcon(win.tools.lineColorBtn, chip->mapToGlobal(chip->rect().center()));
    QCOMPARE(colorOf(win, 1), std::string("#2563eb"));
    QCOMPARE(win.canvas->historySize(), steps + 1);
    QTest::qWait(400);
  }

  void theLineColourRecoloursEveryLineKeepingTheirPoints() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    toolbarColors(win, "#e11d48", "");
    sameValueLit(win, win.tools.lineColorBtn, "every line already wears the line colour");
    toolbarColors(win, "#2563eb", "");
    win.canvas->selectLineByIndex(1);
    previewRevertApply(win, win.tools.lineColorBtn, "line");
    QCOMPARE(colorOf(win, 0), std::string("#2563eb"));
    QCOMPARE(colorOf(win, 1), std::string("#2563eb"));
    QCOMPARE(pointsOf(win, 0), std::string("#e11d48"));   // its points pinned where they were
    QCOMPARE(pointsOf(win, 1), std::string("#22c55e"));
    QCOMPARE(win.canvas->getSelectedLineIdx(), 1);
    sameValueLit(win, win.tools.lineColorBtn, "now every line wears it");
    win.acts.undo->trigger();
    QCOMPARE(colorOf(win, 0), std::string("#e11d48"));
    QCOMPARE(pointsOf(win, 0), std::string());
  }

  void thePointColourMakesEveryLinesPointsWearIt() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    toolbarColors(win, "#e11d48", "");   // '': points follow their line, which line b's do not
    previewRevertApply(win, win.tools.pointColorBtn, "point-follow");
    QCOMPARE(pointsOf(win, 0), std::string());
    QCOMPARE(pointsOf(win, 1), std::string());
    sameValueLit(win, win.tools.pointColorBtn, "every line's points follow it now");
    toolbarColors(win, "#e11d48", "#8000ff");
    previewRevertApply(win, win.tools.pointColorBtn, "point");
    QCOMPARE(pointsOf(win, 0), std::string("#8000ff"));
    QCOMPARE(pointsOf(win, 1), std::string("#8000ff"));
    QCOMPARE(colorOf(win, 0), std::string("#e11d48"));
    sameValueLit(win, win.tools.pointColorBtn, "every line's points wear it now");
    win.acts.undo->trigger();
    QCOMPARE(pointsOf(win, 0), std::string());
  }

  void elsewhereEscapeOrBackHomeNothingChanges() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    toolbarColors(win, "#2563eb", "");
    const stencil::core::Lines before = win.canvas->getLines();
    const int steps = win.canvas->historySize();
    QSignalSpy changed(win.canvas, &stencil::gui::CanvasWidget::changed);
    QWidget* chip = win.tools.lineColorBtn;
    dragIcon(chip, canvasMid(win), offCanvas(win));
    QVERIFY(!win.canvas->previewingEdit() && !lit(win));
    dragIcon(chip, canvasMid(win), iconCentre(chip));
    QVERIFY(!win.canvas->previewingEdit() && !lit(win));
    liftIcon(chip);
    iconMouse(chip, QEvent::MouseMove, canvasMid(win));
    QVERIFY(win.canvas->previewingEdit());
    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(&win, &esc);
    QTRY_VERIFY(!win.canvas->previewingEdit());
    iconMouse(chip, QEvent::MouseButtonRelease, canvasMid(win));
    QApplication::processEvents();
    QVERIFY(!lit(win));
    QVERIFY2(stencil::model::sameLines(win.canvas->getLines(), before) && win.canvas->historySize() == steps && changed.isEmpty(),
             "history untouched");
    QCOMPARE(win.tools.lineColorValue, QColor("#2563eb"));
  }

  void aReadOnlyCompareViewIsNoTarget() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    toolbarColors(win, "#2563eb", "#8000ff");
    win.canvas->setCompareMode(QStringLiteral("vertical"));
    QVERIFY(win.canvas->compareReadOnly());
    notLit(win, win.tools.lineColorBtn, "a compare view takes no line edit");
    notLit(win, win.tools.pointColorBtn, "a compare view takes no line edit");
    win.canvas->setCompareMode(QStringLiteral("none"));
    win.canvas->setViewOnly(true);
    notLit(win, win.tools.lineColorBtn, "a viewer's host project takes no line edit");
    win.canvas->setViewOnly(false);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.colorDrop.gui.moc"
