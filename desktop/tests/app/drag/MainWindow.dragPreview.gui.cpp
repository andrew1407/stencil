// MainWindow GUI e2e — Toolbar icons previewed over the canvas (app/drag/ToolbarBuilderPreviews): over the
// canvas rotate, flip, clear, undo, redo and the Points / Lines boxes show their edit with no step, no change
// signal and the document untouched; off it, on Escape, back on the icon or with the source gone it is gone,
// and a drop there applies it once. STENCIL_DRAG_SHOTS names a folder for the before/preview/after frames.
#include "../../MainWindow.gui.hpp"
#include "iconDragGui.hpp"
#include "iconDrag.hpp"
#include <QSignalSpy>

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
  // What the document is: a preview must leave every part of it, and of its history, as it was.
  struct Doc {
    int step = 0, size = 0, quarters = 0;
    size_t lines = 0;
    bool mirrored = false, points = true, lineMarks = true;
    bool operator==(const Doc& o) const {
      return step == o.step && size == o.size && quarters == o.quarters && lines == o.lines && mirrored == o.mirrored &&
             points == o.points && lineMarks == o.lineMarks;
    }
  };
  static Doc doc(const MainWindow& win) {
    const auto* c = win.canvas;
    return {c->historyStep(), c->historySize(), c->getRotationQuarters(), c->getLines().size(), c->getMirrored(),
            win.settings.showPoints, win.settings.showLines};
  }
  static void loadWithLines(MainWindow& win) {
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    stencil::core::Line a, b;
    a.points = {{20, 20}, {80, 60}};
    b.points = {{40, 90}, {120, 30}};
    for (stencil::core::Line* l : {&a, &b}) l->color = "#e11d48", l->thickness = 4, l->pointSize = 5;
    win.canvas->commitLines({a, b});
    win.acts.showPoints->setChecked(true);   // a persisted switch from an earlier run hides nothing here
    win.acts.showLines->setChecked(true);
    settleLayout(&win, 150);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aTurnPreviewsOverTheCanvasRevertsOffItAndAppliesOnceOnTheDrop() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    const Doc before = doc(win);
    const QSize size = win.canvas->size();
    QSignalSpy changed(win.canvas, &stencil::gui::CanvasWidget::changed);
    QWidget* icon = win.buttonForAction(win.acts.rotateRight);
    shot(win, "rotate-0-before");
    liftIcon(icon);
    iconMouse(icon, QEvent::MouseMove, canvasMid(win));
    QVERIFY2(win.canvas->previewingEdit(), "over the canvas the turn shows");
    const double turned = double(win.canvas->width()) / win.canvas->height(), was = double(size.height()) / size.width();
    QVERIFY2(std::abs(turned - was) < 0.03, "the canvas takes the turned picture's shape");
    QVERIFY2(doc(win) == before && changed.isEmpty(), "…on a copy: no step, no change, nothing to save or send");
    shot(win, "rotate-1-preview");
    iconMouse(icon, QEvent::MouseMove, offCanvas(win));
    QVERIFY(!win.canvas->previewingEdit());
    QCOMPARE(win.canvas->size(), size);
    shot(win, "rotate-2-reverted");
    iconMouse(icon, QEvent::MouseMove, canvasMid(win));
    QVERIFY2(win.canvas->previewingEdit(), "coming back shows it again");
    dropIcon(icon, canvasMid(win));
    QTRY_COMPARE(win.canvas->getRotationQuarters(), (before.quarters + 1) % 4);
    QVERIFY(!win.canvas->previewingEdit());
    QCOMPARE(win.canvas->historySize(), before.size + 1);   // exactly one step, as the click
    QCOMPARE(int(win.canvas->getLines().size()), 2);
    shot(win, "rotate-3-applied");
    win.acts.undo->trigger();
    QCOMPARE(win.canvas->getRotationQuarters(), before.quarters);
  }

  void releasedElsewhereOnEscapeOrOnItsIconNothingChanges() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    const Doc before = doc(win);
    QSignalSpy changed(win.canvas, &stencil::gui::CanvasWidget::changed);
    QWidget* flip = win.buttonForAction(win.acts.flipImage);
    dragIcon(flip, canvasMid(win), offCanvas(win));
    QVERIFY(!win.canvas->previewingEdit() && doc(win) == before);
    dragIcon(flip, canvasMid(win), iconCentre(flip));
    QVERIFY(!win.canvas->previewingEdit() && doc(win) == before);
    liftIcon(flip);
    iconMouse(flip, QEvent::MouseMove, canvasMid(win));
    QVERIFY(win.canvas->previewingEdit());
    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(&win, &esc);
    QTRY_VERIFY(!win.canvas->previewingEdit());
    iconMouse(flip, QEvent::MouseButtonRelease, canvasMid(win));
    QApplication::processEvents();
    QVERIFY2(doc(win) == before && changed.isEmpty(), "history untouched: no step, nothing redone away");
    QVERIFY(!win.canvas->canRedo());
  }

  void clearUndoAndRedoPreviewTheirStep() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    QWidget* clear = win.buttonForAction(win.acts.clearAll);
    liftIcon(clear);
    iconMouse(clear, QEvent::MouseMove, canvasMid(win));
    QVERIFY(win.canvas->previewingEdit());
    QCOMPARE(int(win.canvas->getLines().size()), 2);   // the lines go from the picture alone
    shot(win, "clear-1-preview");
    ModalSeen yes;   // the drop asks as the click does
    yes.accept = true;
    catchModal(yes, 3000);
    dropIcon(clear, canvasMid(win));
    QTRY_VERIFY(win.canvas->getLines().empty());
    const Doc cleared = doc(win);
    QWidget* undo = win.buttonForAction(win.acts.undo);
    QWidget* redo = win.buttonForAction(win.acts.redo);
    QVERIFY2(!redo->isEnabled(), "nothing to redo: no drag starts");
    liftIcon(undo);
    iconMouse(undo, QEvent::MouseMove, canvasMid(win));
    QVERIFY2(win.canvas->previewingEdit() && doc(win) == cleared, "undo previews the step before, taking none");
    shot(win, "undo-1-preview");
    dropIcon(undo, offCanvas(win));
    QVERIFY(doc(win) == cleared && !win.canvas->canRedo());
    dragIcon(undo, canvasMid(win), canvasMid(win));
    QTRY_COMPARE(int(win.canvas->getLines().size()), 2);
    QCOMPARE(win.canvas->historyStep(), cleared.step - 1);
    QVERIFY(win.canvas->canRedo() && redo->isEnabled());
    liftIcon(redo);
    iconMouse(redo, QEvent::MouseMove, canvasMid(win));
    QVERIFY(win.canvas->previewingEdit() && win.canvas->getLines().size() == 2);
    dropIcon(redo, canvasMid(win));
    QTRY_VERIFY(win.canvas->getLines().empty());
    QCOMPARE(win.canvas->historyStep(), cleared.step);
  }

  void thePointsAndLinesBoxesPreviewToggledAndToggleOnTheDrop() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    QCheckBox* points = win.tools.showPointsCheck;
    const bool on = points->isChecked();
    const Doc before = doc(win);
    liftIcon(points);
    iconMouse(points, QEvent::MouseMove, canvasMid(win));
    QVERIFY2(win.canvas->previewingEdit() && points->isChecked() == on && doc(win) == before,
             "the canvas shows the points toggled; the box and the setting stay");
    shot(win, "points-1-preview");
    dropIcon(points, offCanvas(win));
    QVERIFY(!win.canvas->previewingEdit() && points->isChecked() == on);
    dragIcon(points, canvasMid(win), canvasMid(win));
    QTRY_COMPARE(points->isChecked(), !on);
    QCOMPARE(win.acts.showPoints->isChecked(), !on);
    QCOMPARE(win.settings.showPoints, !on);
    auto* caption = win.tools.showLinesCheck->parentWidget()->findChild<QLabel*>(QStringLiteral("toggleCaption"));
    QVERIFY(caption);
    const bool lines = win.tools.showLinesCheck->isChecked();
    dragIcon(caption, canvasMid(win), canvasMid(win));
    QTRY_COMPARE(win.tools.showLinesCheck->isChecked(), !lines);   // its caption drags as the box does
    QCOMPARE(win.canvas->historySize(), before.size);   // a view switch, never an undo step
  }

  void aSourceGoneMidDragTakesItsPreviewDown() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    loadWithLines(win);
    auto* caption = win.tools.showPointsCheck->parentWidget()->findChild<QLabel*>(QStringLiteral("toggleCaption"));
    QVERIFY(caption);
    const Doc before = doc(win);
    liftIcon(caption);
    iconMouse(caption, QEvent::MouseMove, canvasMid(win));
    QVERIFY(win.canvas->previewingEdit());
    delete caption;
    QApplication::processEvents();
    QVERIFY(!win.canvas->previewingEdit() && doc(win) == before);
    QCOMPARE(dropGlows(win, stencil::support::DROP_GLOW_NAME), 0);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.dragPreview.gui.moc"
