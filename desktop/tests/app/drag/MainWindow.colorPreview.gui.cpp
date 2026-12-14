// MainWindow GUI e2e — a dragged colour previewing where it would land (support/drag/colorDrag over dropSpots,
// app/drag/ToolbarBuilderColorDrops): a Lines-table chip shows it and the canvas its line repainted, a row chip
// recolours every line from the canvas, the table's titles take either kind of colour, and the Blank swatch shows
// the page in it; leaving puts all back exactly and a drop is one step. STENCIL_DRAG_SHOTS names a folder for frames.
#include "../../MainWindow.gui.hpp"
#include "valueDragGui.hpp"
#include "lineUnion.hpp"
#include <QSignalSpy>

using stencil::core::Lines;

class MainWindowGuiTest : public QObject {
  Q_OBJECT
  VALUE_DRAG_HELPERS

  static QColor faceOf(QWidget* chip) { return chip->grab().toImage().pixelColor(7, 7); }
  static QImage picture(MainWindow& win) { return win.canvas->grab().toImage(); }
  static std::string colorOf(const MainWindow& win, int i) { return win.canvas->getLines()[i].color; }
  static std::string pointsOf(const MainWindow& win, int i) { return win.canvas->getLines()[i].pointColor; }
  static void toolbarLine(MainWindow& win, const char* hex) {
    win.settings.defaultColor = QString::fromLatin1(hex);
    win.tools.lineColorValue = QColor(hex);
    win.updateColorSwatch(win.tools.lineColorBtn, QColor(hex));
  }

  // Hovering `at` previews on a copy, leaving is back to the pixel, a drop is one step.
  static void previewRevertApply(MainWindow& win, QWidget* source, const QPoint& at, QWidget* glow,
                                 const char* shot = "") {
    const Lines before = win.canvas->getLines();
    const int steps = win.canvas->historySize();
    const QImage was = picture(win);
    QVERIFY2(litNow(glow), "lit while the colour is carried");
    iconMouse(source, QEvent::MouseMove, at);
    QVERIFY2(win.canvas->previewingEdit() && picture(win) != was, "hovered, the canvas shows it");
    if (*shot) shotTo(win, shot);
    QVERIFY(stencil::model::sameLines(win.canvas->getLines(), before));
    iconMouse(source, QEvent::MouseMove, offTargets(win));
    QVERIFY2(!win.canvas->previewingEdit() && picture(win) == was, "left, back to the pixel");
    iconMouse(source, QEvent::MouseMove, at);
    dropIcon(source, at);
    QTRY_COMPARE(win.canvas->historySize(), steps + 1);
    QVERIFY(!win.canvas->previewingEdit() && !litNow(glow));
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aRowChipHoveredShowsTheColourAndItsLineRepainted() {
    MainWindow win(nullptr, false);
    QVERIFY(seedLines(win));
    toolbarLine(win, "#ffd400");
    QTableWidget* t = linesOf(win);
    QWidget* chip = chipAt(t, 0, POINT_CHIP_COL);
    const QColor own = faceOf(chip);
    liftAt(win.tools.lineColorBtn, iconCentre(win.tools.lineColorBtn), offTargets(win));
    iconMouse(win.tools.lineColorBtn, QEvent::MouseMove, iconCentre(chip));
    QCOMPARE(faceOf(chip), QColor("#ffd400"));
    shotTo(win, "color-toolbar-line-onto-row-point-chip");
    iconMouse(win.tools.lineColorBtn, QEvent::MouseMove, offTargets(win));
    QCOMPARE(faceOf(chip), own);
    QVERIFY(!win.canvas->previewingEdit());
    dropIcon(win.tools.lineColorBtn, offTargets(win));
    liftAt(win.tools.lineColorBtn, iconCentre(win.tools.lineColorBtn), offTargets(win));
    previewRevertApply(win, win.tools.lineColorBtn, iconCentre(chipAt(t, 0, POINT_CHIP_COL)), chipAt(t, 0, POINT_CHIP_COL)->parentWidget());
    QCOMPARE(pointsOf(win, 0), std::string("#ffd400"));
    QCOMPARE(colorOf(win, 0), std::string("#ff0000"));
  }

  void aRowChipOntoTheCanvasRecoloursEveryLine() {
    MainWindow win(nullptr, false);
    QVERIFY(seedLines(win));
    QWidget* chip = chipAt(linesOf(win), 1, LINE_CHIP_COL);
    liftAt(chip, iconCentre(chip), offTargets(win));
    previewRevertApply(win, chip, canvasMid(win), win.scroll);
    QCOMPARE(colorOf(win, 0), std::string("#0000ff"));
    QCOMPARE(pointsOf(win, 0), std::string("#ff0000"));   // its points pinned where they were
    win.acts.undo->trigger();
    QCOMPARE(colorOf(win, 0), std::string("#ff0000"));
  }

  void theTitlesTakeEitherKindOfColour() {
    MainWindow win(nullptr, false);
    QVERIFY(seedLines(win));
    // The toolbar's point colour onto "Line": every line's line colour.
    win.settings.defaultPointColor = QStringLiteral("#8000ff");
    win.updateColorSwatch(win.tools.pointColorBtn, QColor("#8000ff"));
    liftAt(win.tools.pointColorBtn, iconCentre(win.tools.pointColorBtn), offTargets(win));
    previewRevertApply(win, win.tools.pointColorBtn, headAt(win, false), headZone(win, false));
    QCOMPARE(colorOf(win, 0), std::string("#8000ff"));
    QCOMPARE(colorOf(win, 1), std::string("#8000ff"));
    // A row's line chip onto "Line", then onto "Point": every line's line, then point colour.
    win.canvas->selectLineByIndex(0);
    win.canvas->setSelectedLineColor(QStringLiteral("#0000ff"));   // line 1, made unlike the other
    settleLayout(&win, 50);
    QWidget* blue = chipAt(linesOf(win), 0, LINE_CHIP_COL);
    liftAt(blue, iconCentre(blue), offTargets(win));
    previewRevertApply(win, blue, headAt(win, false), headZone(win, false), "color-row-swatch-onto-line-title");
    QCOMPARE(colorOf(win, 1), std::string("#0000ff"));
    settleLayout(&win, 50);
    QWidget* chip = chipAt(linesOf(win), 0, LINE_CHIP_COL);
    liftAt(chip, iconCentre(chip), offTargets(win));
    previewRevertApply(win, chip, headAt(win, true), headZone(win, true));
    QCOMPARE(pointsOf(win, 0), std::string("#0000ff"));
    QCOMPARE(pointsOf(win, 1), std::string("#0000ff"));
  }

  void theBlankSwatchShowsThePageInTheColourWhileHovered() {
    MainWindow win(nullptr, false);
    win.resize(780, 560);
    win.show();
    win.parts.sourceOpener.createBlankImage(QColor("#000000"), 200, 150);
    QTRY_VERIFY(win.nameBar.blankColorBtn->isVisible());
    settleLayout(&win, 150);
    toolbarLine(win, "#ffd400");
    QWidget* blank = win.nameBar.blankColorBtn;
    const QImage was = picture(win);
    liftAt(win.tools.lineColorBtn, iconCentre(win.tools.lineColorBtn), offTargets(win));
    QVERIFY(litNow(blank));
    iconMouse(win.tools.lineColorBtn, QEvent::MouseMove, iconCentre(blank));
    QVERIFY(win.canvas->previewingEdit());
    const QImage shown = picture(win);
    QCOMPARE(shown.pixelColor(shown.width() / 2, shown.height() / 2).name(), QString("#ffd400"));
    shotTo(win, "color-toolbar-line-onto-blank");
    iconMouse(win.tools.lineColorBtn, QEvent::MouseMove, offTargets(win));
    QVERIFY(!win.canvas->previewingEdit() && picture(win) == was);
    QCOMPARE(win.projectHost.docSource.blankColor, QString("#000000"));
    iconMouse(win.tools.lineColorBtn, QEvent::MouseMove, iconCentre(blank));
    dropIcon(win.tools.lineColorBtn, iconCentre(blank));
    QTRY_COMPARE(QColor(win.projectHost.docSource.blankColor).name(), QString("#ffd400"));
    QVERIFY(!win.canvas->previewingEdit());
  }

  void escapeOverAChipPutsItBack() {
    MainWindow win(nullptr, false);
    QVERIFY(seedLines(win));
    toolbarLine(win, "#ffd400");
    QWidget* chip = chipAt(linesOf(win), 1, LINE_CHIP_COL);
    const QColor own = faceOf(chip);
    const Lines before = win.canvas->getLines();
    liftAt(win.tools.lineColorBtn, iconCentre(win.tools.lineColorBtn), offTargets(win));
    iconMouse(win.tools.lineColorBtn, QEvent::MouseMove, iconCentre(chip));
    QVERIFY(win.canvas->previewingEdit());
    escapeIn(win);
    QTRY_VERIFY(!win.canvas->previewingEdit());
    iconMouse(win.tools.lineColorBtn, QEvent::MouseButtonRelease, iconCentre(chip));
    QApplication::processEvents();
    QCOMPARE(faceOf(chip), own);
    QVERIFY(stencil::model::sameLines(win.canvas->getLines(), before));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.colorPreview.gui.moc"
