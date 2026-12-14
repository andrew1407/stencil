// MainWindow GUI e2e — A selector's value dragged (app/drag/ToolbarBuilderSelects, browser twin
// ui/drag/value/selectDrag.js): the closed Line style and bar Style lift their value as a chip onto the canvas and
// each other, a list row lands on the selectors of its kind, each hover previews and leaving reverts, and a plain
// click still opens the list. STENCIL_DRAG_SHOTS names a folder for one frame per case.
#include "../../MainWindow.gui.hpp"
#include "iconDragGui.hpp"
#include "iconDrag.hpp"
#include <QSignalSpy>
#include "SelectedLineBar.hpp"

using stencil::core::Line;
using stencil::gui::SearchComboBox;
using stencil::support::DROP_GLOW_NAME;
using stencil::support::DROP_TARGET_PROPERTY;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  static QPoint canvasMid(const MainWindow& win) { return win.scroll->mapToGlobal(win.scroll->rect().center()); }
  static void shot(MainWindow& win, const char* name) {
    const QString dir = qEnvironmentVariable("STENCIL_DRAG_SHOTS");
    if (dir.isEmpty()) return;
    QDir().mkpath(dir);
    win.grab().save(dir + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
  }
  // Two lines, solid and dotted, the dotted one selected; the toolbar's style solid.
  static void loadWithLines(MainWindow& win) {
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    win.resize(780, 560);   // the wrapped tool rows on the offscreen screen, where widgetAt finds them
    Line a, b;
    a.points = {{20, 20}, {160, 60}, {260, 30}};
    b.points = {{40, 140}, {280, 50}};
    for (Line* l : {&a, &b}) l->color = "#e11d48", l->thickness = 6, l->pointSize = 8;
    a.style = "solid";
    b.style = "dotted";
    win.canvas->commitLines({a, b});
    win.tools.lineStyle->setCurrentIndex(win.tools.lineStyle->findData(QStringLiteral("solid")));
    win.canvas->selectLineByIndex(1);
    settleLayout(&win, 200);
    QVERIFY(QApplication::widgetAt(iconCentre(win.tools.lineStyle)) == win.tools.lineStyle);
    QVERIFY(QApplication::widgetAt(iconCentre(win.selectedLineBar->styleField())) == win.selectedLineBar->styleField());
  }
  static SearchComboBox* tool(MainWindow& win) { return static_cast<SearchComboBox*>(win.tools.lineStyle); }
  static SearchComboBox* bar(MainWindow& win) { return static_cast<SearchComboBox*>(win.selectedLineBar->styleField()); }
  static bool lit(QWidget* w) { return w->property(DROP_TARGET_PROPERTY).toBool(); }
  static QStringList styles(const MainWindow& win) {
    QStringList out;
    for (const Line& l : win.canvas->getLines()) out << QString::fromStdString(l.style);
    return out;
  }
  static QPoint rowOf(SearchComboBox* c, const QString& value) {
    c->showPopup();
    QListView* list = c->popupList();
    for (int r = 0; r < list->model()->rowCount(); ++r)
      if (list->model()->index(r, 0).data(Qt::UserRole).toString() == value)
        return list->viewport()->mapToGlobal(list->visualRect(list->model()->index(r, 0)).center());
    return {};
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void theClosedLineStyleLiftsItsValueOntoTheBarsStyle() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    QVERIFY(bar(win)->isVisible());
    const int steps = win.canvas->historySize();
    liftIcon(tool(win));
    QVERIFY2(stencil::support::iconDragActive(tool(win)), "the closed selector lifts past the slop");
    QVERIFY2(!tool(win)->popupWindow() || !tool(win)->popupWindow()->isVisible(), "…and opens no list");
    auto* chip = win.findChild<QWidget*>(QStringLiteral("selectDragChip"));
    QVERIFY2(chip && chip->isVisible(), "a chip of its label rides along");
    QVERIFY2(lit(bar(win)) && lit(win.scroll), "the bar's Style and the canvas would change, so both glow");
    QVERIFY2(!lit(tool(win)), "the source is no target");
    iconMouse(tool(win), QEvent::MouseMove, iconCentre(bar(win)));
    QCOMPARE(bar(win)->currentData().toString(), QStringLiteral("solid"));
    QVERIFY2(win.canvas->previewingEdit(), "the selected line previews it");
    shot(win, "closed-lift-over-bar");
    iconMouse(tool(win), QEvent::MouseMove, iconCentre(win.tools.headerToolbar));
    QCOMPARE(bar(win)->currentData().toString(), QStringLiteral("dotted"));
    QVERIFY(!win.canvas->previewingEdit());
    dropIcon(tool(win), iconCentre(bar(win)));
    QTRY_COMPARE(styles(win), QStringList({"solid", "solid"}));
    QCOMPARE(win.canvas->historySize(), steps + 1);
    QCOMPARE(win.settings.defaultStyle, QStringLiteral("solid"));
    QCOMPARE(dropGlows(win, DROP_GLOW_NAME), 0);
    QVERIFY2(!win.findChild<QWidget*>(QStringLiteral("selectDragChip")), "the chip goes with the drag");
  }

  void theBarsStyleLiftsOntoTheCanvasAndTheToolbar() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    const int steps = win.canvas->historySize();
    liftIcon(bar(win));
    QVERIFY(lit(win.scroll) && lit(tool(win)));
    iconMouse(bar(win), QEvent::MouseMove, canvasMid(win));
    QVERIFY2(win.canvas->previewingEdit(), "every line previews dotted");
    QCOMPARE(tool(win)->currentData().toString(), QStringLiteral("solid"));
    shot(win, "closed-bar-over-canvas");
    dropIcon(bar(win), canvasMid(win));
    QTRY_COMPARE(styles(win), QStringList({"dotted", "dotted"}));
    QCOMPARE(win.canvas->historySize(), steps + 1);
    QCOMPARE(win.settings.defaultStyle, QStringLiteral("solid"));   // the toolbar's style stays
    dragIcon(bar(win), iconCentre(tool(win)), iconCentre(tool(win)));
    QTRY_COMPARE(win.settings.defaultStyle, QStringLiteral("dotted"));
    QCOMPARE(win.canvas->historySize(), steps + 1);   // a new line's style takes no step
    QCOMPARE(dropGlows(win, DROP_GLOW_NAME), 0);
  }

  void aClickStillOpensTheListAndEscapeEndsALift() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    iconMouse(tool(win), QEvent::MouseButtonPress, iconCentre(tool(win)));
    iconMouse(tool(win), QEvent::MouseButtonRelease, iconCentre(tool(win)));
    QTRY_VERIFY(tool(win)->popupWindow() && tool(win)->popupWindow()->isVisible());
    tool(win)->hidePopup();
    QTest::qWait(200);
    liftIcon(tool(win));
    QVERIFY(dropGlows(win, DROP_GLOW_NAME) >= 2);
    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(tool(win), &esc);
    iconMouse(tool(win), QEvent::MouseButtonRelease, iconCentre(win.tools.headerToolbar));
    QTest::qWait(400);
    QCOMPARE(dropGlows(win, DROP_GLOW_NAME), 0);
    QVERIFY2(!tool(win)->popupWindow()->isVisible(), "a press that lifted opens no list");
    QCOMPARE(styles(win), QStringList({"solid", "dotted"}));
  }

  void aToolbarRowLandsOnTheBarsStyleAndABarRowOnTheCanvas() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    const int steps = win.canvas->historySize();
    QWidget* port = tool(win)->popupList()->viewport();
    iconMouse(port, QEvent::MouseButtonPress, rowOf(tool(win), QStringLiteral("dashed")));
    iconMouse(port, QEvent::MouseMove, iconCentre(bar(win)));
    QVERIFY2(lit(bar(win)) && lit(tool(win)), "the row lights the bar's Style and its own selector");
    QCOMPARE(bar(win)->currentData().toString(), QStringLiteral("dashed"));
    shot(win, "row-over-bar");
    iconMouse(port, QEvent::MouseButtonRelease, iconCentre(bar(win)));
    QTRY_COMPARE(styles(win), QStringList({"solid", "dashed"}));
    QCOMPARE(win.canvas->historySize(), steps + 1);
    QCOMPARE(win.settings.defaultStyle, QStringLiteral("solid"));
    tool(win)->hidePopup();
    QTest::qWait(200);
    QWidget* barPort = bar(win)->popupList()->viewport();
    iconMouse(barPort, QEvent::MouseButtonPress, rowOf(bar(win), QStringLiteral("dotted")));
    iconMouse(barPort, QEvent::MouseMove, canvasMid(win));
    QVERIFY2(win.canvas->previewingEdit(), "a bar row previews every line on the canvas");
    iconMouse(barPort, QEvent::MouseButtonRelease, canvasMid(win));
    QTRY_COMPARE(styles(win), QStringList({"dotted", "dotted"}));
    QCOMPARE(win.canvas->historySize(), steps + 2);
    QCOMPARE(win.settings.defaultStyle, QStringLiteral("solid"));
    bar(win)->hidePopup();
    QCOMPARE(dropGlows(win, DROP_GLOW_NAME), 0);
  }

  void aSelectorAlreadyHoldingTheValueLightsAndTakesNothing() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    win.canvas->selectLineByIndex(0);   // the solid line: the bar's Style shows Solid, as the toolbar's
    settleLayout(&win, 100);
    QCOMPARE(bar(win)->currentData().toString(), QStringLiteral("solid"));
    const int steps = win.canvas->historySize();
    QSignalSpy changes(win.canvas, &CanvasWidget::changed), picks(win.canvas, &CanvasWidget::selectionChanged);
    liftIcon(tool(win));
    QVERIFY2(lit(bar(win)) && lit(win.scroll), "the bar's Style holding it lights all the same");
    dropIcon(tool(win), iconCentre(bar(win)));
    QTest::qWait(50);
    QCOMPARE(styles(win), QStringList({"solid", "dotted"}));
    QCOMPARE(win.canvas->historySize(), steps);   // no change, no step
    QVERIFY(changes.isEmpty() && picks.isEmpty());
    QCOMPARE(dropGlows(win, DROP_GLOW_NAME), 0);
  }

  void theClosedFilterLightsTheCanvasAndItsDropTakesNothing() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    auto* filter = static_cast<SearchComboBox*>(win.tools.imageFilter);
    const QString was = win.settings.imageFilter;
    const int steps = win.canvas->historySize();
    QSignalSpy changes(win.canvas, &CanvasWidget::changed), filters(filter, &QComboBox::currentIndexChanged);
    liftIcon(filter);
    QVERIFY2(lit(win.scroll), "the canvas is its target, wearing its value already");
    dropIcon(filter, canvasMid(win));
    QTest::qWait(50);
    QCOMPARE(win.settings.imageFilter, was);
    QCOMPARE(win.canvas->historySize(), steps);
    QVERIFY(changes.isEmpty() && filters.isEmpty());
    QCOMPARE(dropGlows(win, DROP_GLOW_NAME), 0);
  }

  void aFilterRowLandsOnItsOwnSelector() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    auto* filter = static_cast<SearchComboBox*>(win.tools.imageFilter);
    const QString was = filter->currentData().toString();
    const QString other = filter->itemData(filter->currentIndex() == 1 ? 2 : 1).toString();
    QWidget* port = filter->popupList()->viewport();
    iconMouse(port, QEvent::MouseButtonPress, rowOf(filter, other));
    iconMouse(port, QEvent::MouseMove, iconCentre(filter));
    QVERIFY2(lit(filter) && filter->currentData().toString() == other, "its selector glows and shows the row");
    iconMouse(port, QEvent::MouseMove, iconCentre(win.tools.headerToolbar));
    QCOMPARE(filter->currentData().toString(), was);
    iconMouse(port, QEvent::MouseMove, iconCentre(filter));
    iconMouse(port, QEvent::MouseButtonRelease, iconCentre(filter));
    QTRY_COMPARE(win.settings.imageFilter, other);
    QCOMPARE(dropGlows(win, DROP_GLOW_NAME), 0);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.selectorDrag.gui.moc"
