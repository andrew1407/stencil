// MainWindow GUI e2e — the window's COMPOSITION pin: what the constructor builds, and in
// which order. Construction order is observable — tab order, sibling stacking, the order
// findChildren reports, dock placement, toolbar rows — so the ctor's setup phases may be
// re-cut freely but must leave every expectation below byte-identical. A deliberate UI
// change re-records them, in its own commit, the way tests/pins re-records a render.
#include "../../MainWindow.gui.hpp"
#include "../../../src/app/project/ProjectTitleController.hpp"

namespace {
  // One widget, named so a failure reads: class plus objectName.
  QString tag(const QWidget* w) {
    const QString name = w->objectName();
    return QString::fromLatin1(w->metaObject()->className()) +
           (name.isEmpty() ? QString() : "#" + name);
  }

  // Every focusable widget of `start`'s window, in tab order — which Qt derives from
  // CREATION order for all of them, since nothing here calls setTabOrder.
  QStringList focusChain(QWidget* start) {
    QStringList out;
    QWidget* w = start;
    for (int i = 0; i < 4000; ++i) {
      w = w->nextInFocusChain();
      if (!w || w == start) break;
      if (w->focusPolicy() != Qt::NoFocus && w->window() == start->window()) out << tag(w);
    }
    return out;
  }

  // That chain with each run of one class collapsed to "Class N": compact, and still
  // sensitive to any widget built out of turn.
  QString focusRuns(const QStringList& chain) {
    QStringList runs;
    for (const QString& e : chain) {
      const QString cls = e.section(u'#', 0, 0);
      if (!runs.isEmpty() && runs.last().section(u' ', 0, 0) == cls)
        runs.last() = cls + " " + QString::number(runs.last().section(u' ', 1, 1).toInt() + 1);
      else
        runs << cls + " 1";
    }
    return runs.join(u'|');
  }

  // …and the named widgets in it, which is what a reader can actually locate.
  QString focusMarks(const QStringList& chain) {
    QStringList marks;
    for (const QString& e : chain) {
      const QString name = e.section(u'#', 1);
      if (!name.isEmpty() && !name.startsWith("qt_") && !name.startsWith("Scroll")) marks << name;
    }
    return marks.join(u' ');
  }

  // Direct child widgets in QObject order — the stacking of siblings nobody raised.
  QString childOrder(const QWidget* parent) {
    QStringList out;
    for (QObject* o : parent->children())
      if (auto* w = qobject_cast<QWidget*>(o)) out << tag(w);
    return out.join(u' ');
  }
}

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // Re-record by running this binary with -maxwarnings 0: every failure prints the
  // string it actually saw.
  void constructionOrderIsPinned() {
    MainWindow win(nullptr, false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));

    const QStringList chain = focusChain(&win);
    QCOMPARE(chain.size(), 119);
    QCOMPARE(focusRuns(chain),
             QStringLiteral(
                 "stencil::gui::CanvasWidget 1|QScrollArea 1|QToolButton 2|QTabWidget 1|"
                 "QTabBar 1|QToolButton 2|QTableWidget 2|QPushButton 1|"
                 "stencil::gui::ExprSpinBox 1|QLineEdit 1|QPushButton 1|"
                 "stencil::gui::ExprSpinBox 1|QLineEdit 1|stencil::gui::ExprSpinBox 1|"
                 "QLineEdit 1|stencil::gui::ExprSpinBox 1|QLineEdit 1|QComboBox 1|QPushButton 3|"
                 "stencil::gui::ExprSpinBox 1|QLineEdit 1|QPushButton 1|QToolButton 6|QScrollArea 1|"
                 "QToolButton 2|QPlainTextEdit 1|QToolButton 5|QComboBox 2|QLineEdit 1|"
                 "QToolButton 2|QLineEdit 1|QToolButton 5|QComboBox 2|QToolButton 19|QComboBox 1|QToolButton 11|"
                 "stencil::gui::ExprSpinBox 1|QLineEdit 1|stencil::gui::ExprSpinBox 1|"
                 "QLineEdit 1|QComboBox 1|QToolButton 1|QComboBox 1|QCheckBox 2|"
                 "QToolButton 1|QComboBox 1|QToolButton 2|"
                 "stencil::gui::ExprDoubleSpinBox 1|QLineEdit 1|"
                 "stencil::gui::ExprDoubleSpinBox 1|QLineEdit 1|QCheckBox 1|QLineEdit 2|"
                 "QToolButton 13"));
    QCOMPARE(focusMarks(chain),
             QStringLiteral("canvasViewport selectionTabs pointsTable linesList "
                            "selectedLineColorSwatch selectedLinePointSwatch "
                            "selectedLineFillSwatch selectedLineFillClear "
                            "selectedLineUnchain selectedLineDeselect chatJumpBtn "
                            "chatJumpBtn chatInput chatSend chatAttach chatGear chatMore "
                            "chatClear zoomCombo controlsPill projectNameField openImageBtn "
                            "openAnotherImageBtn drawFaceBtn drawFaceBtn formulaPill chatFsLock"));

    // The canvas overlay is the incognito frame alone: the project drag zones and the split
    // image-drop zones are the WINDOW's children, so they cover it whole.
    auto* viewport = win.findChild<QScrollArea*>("canvasViewport")->viewport();
    QCOMPARE(childOrder(viewport), QStringLiteral("stencil::gui::CanvasWidget stencil::gui::IncognitoOverlay"));

    // The central column: the canvas row, then the coord readout, then the drop hint.
    QStringList central;
    for (int i = 0; i < win.centralLayout->count(); ++i) {
      QLayoutItem* it = win.centralLayout->itemAt(i);
      central << (it->widget() ? tag(it->widget()) : QStringLiteral("<layout>"));
    }
    QCOMPARE(central.join(u' '), QStringLiteral("<layout> QWidget#canvasFoot"));
    // …the foot holding the readout over the hint's slot, unspaced, so the hint's gap folds with it.
    QWidget* foot = win.findChild<QWidget*>("canvasFoot");
    QStringList under;
    for (int i = 0; foot && i < foot->layout()->count(); ++i) under << tag(foot->layout()->itemAt(i)->widget());
    QCOMPARE(under.join(u' '), QStringLiteral("QLabel#coordStatus QWidget#dropHintSlot"));

    // Toolbar rows of the editor shell, in the order addToolBar/addToolBarBreak ran (4 =
    // Qt::TopToolBarArea).
    QStringList bars;
    for (QToolBar* tb : win.findChildren<QToolBar*>())
      bars << tag(tb) + "@" + QString::number(int(win.editor->toolBarArea(tb)));
    QCOMPARE(bars.join(u' '),
             QStringLiteral("QToolBar#headerToolbar@4 QToolBar#mainToolbar@4"));

    // Docks, in creation order, with the area each was added to and its boot visibility (2 = Right,
    // 4 = Top, 1 = Left): the editor shell's three, then the window's own chat dock, which is
    // session-transient — hidden at its default left placement.
    QStringList docks;
    for (QDockWidget* d : win.findChildren<QDockWidget*>()) {
      QMainWindow* host = d == win.chatDock ? static_cast<QMainWindow*>(&win) : win.editor;
      docks << tag(d) + "@" + QString::number(int(host->dockWidgetArea(d))) +
                   (d->isHidden() ? ":hidden" : ":shown");
    }
    QCOMPARE(docks.join(u' '),
             QStringLiteral("stencil::gui::SelectionPanel#selectionPanelDock@2:shown "
                            "QDockWidget#selectedLineDock@4:hidden "
                            "QDockWidget#imageInfoDock@4:shown "
                            "stencil::gui::ChatDock#llmChatDock@1:hidden"));

    // The controllers and overlays the ctor owns all exist, and the window is wired to
    // its own filters (Escape leaves fullscreen from any focus; the viewport zooms).
    QVERIFY(win.notify && win.remote.session && win.dataExport && win.remoteSync &&
            win.projectTransfer && win.overlays.tooltip && win.arrowPan && win.projectTitle &&
            win.parts.view.scrollbarHideTimer && win.parts.chatDockHost.chatNaturalMin.width() > 0);
    QVERIFY(win.testAttribute(Qt::WA_Hover));
    QVERIFY(win.acceptDrops());
    QCOMPARE(win.windowTitle(), QStringLiteral("Stencil"));
  }

  // eventFilter is a chain of concern-sized handlers run top to bottom, most deliberately NOT
  // consuming: the verdict per (object, event) and the fall-through are the contract pinned here.
  void eventFilterVerdictsArePinned() {
    MainWindow win(nullptr, false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    auto* bar = win.parts.view.canvasScrollBar(Qt::Vertical);
    QVERIFY(bar);

    // An Enter on a canvas scrollbar is observed (it pins the bar visible) and passed on —
    // the blocked-cursor handler after it sees the very same event.
    QEnterEvent enter(QPointF(1, 1), QPointF(1, 1), QPointF(1, 1));
    QCOMPARE(win.eventFilter(bar, &enter), false);
    QVERIFY(win.parts.view.scrollbarHovered);
    QEvent leave(QEvent::Leave);
    QCOMPARE(win.eventFilter(bar, &leave), false);
    QVERIFY(!win.parts.view.scrollbarHovered);

    // A text box owns the standard editing chords: ShortcutOverride is CLAIMED there, so the
    // canvas action sharing the chord never fires. The same key elsewhere is left alone.
    auto* box = win.findChild<QPlainTextEdit*>("chatInput");
    QVERIFY(box);
    QKeyEvent selectAll(QEvent::ShortcutOverride, Qt::Key_A, Qt::ControlModifier, "a");
    QCOMPARE(win.eventFilter(box, &selectAll), true);
    QKeyEvent selectAllElsewhere(QEvent::ShortcutOverride, Qt::Key_A, Qt::ControlModifier, "a");
    QCOMPARE(win.eventFilter(&win, &selectAllElsewhere), false);

    // Escape with no popover open and not in fullscreen is nobody's: it travels on.
    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QCOMPARE(win.eventFilter(&win, &esc), false);

    // The zoom field opens its preset list on a keyboard focus, and never consumes — its
    // caret and typing must behave like any line edit's.
    QFocusEvent tabIn(QEvent::FocusIn, Qt::TabFocusReason);
    QCOMPARE(win.eventFilter(win.zoom->lineEdit(), &tabIn), false);

    // A left press on the empty viewport margin is left alone while nothing is selected…
    QWidget* viewport = win.findChild<QScrollArea*>("canvasViewport")->viewport();
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(4, 4), QPointF(4, 4), Qt::LeftButton,
                      Qt::LeftButton, Qt::NoModifier);
    QCOMPARE(win.eventFilter(viewport, &press), false);
    // …and a plain wheel over it scrolls rather than zooming (only Ctrl+wheel zooms).
    QWheelEvent wheel(QPointF(4, 4), QPointF(4, 4), QPoint(), QPoint(0, 120), Qt::NoButton,
                      Qt::NoModifier, Qt::NoScrollPhase, false);
    QCOMPARE(win.eventFilter(viewport, &wheel), false);

    // A double-click on the read-only project name enters the inline edit and is consumed.
    QVERIFY(win.nameBar.field);
    QMouseEvent dbl(QEvent::MouseButtonDblClick, QPointF(2, 2), QPointF(2, 2), Qt::LeftButton,
                    Qt::LeftButton, Qt::NoModifier);
    const bool wasEditing = win.nameBar.editing;
    QCOMPARE(win.eventFilter(win.nameBar.field, &dbl), !wasEditing);
    if (!wasEditing) win.projectTitle->cancelProjectName();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.composition.gui.moc"
