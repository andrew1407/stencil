// MainWindow GUI e2e — the points panel under a narrow window (app/narrow/NarrowLayoutPanel, browser
// css/animations/responsive.css and collapse.css): stacking under the canvas at 960, folding to its header and back,
// its height over its rows, and widening putting back the side panel. Shared ground is MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "../../../src/app/narrow/NarrowLayout.hpp"

#include <QHeaderView>
#include <QTableWidget>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // A resize at rest: past the drag's settle, so the step is the exact one. A member, for the friend's reach.
  static void resizeTo(stencil::gui::MainWindow& win, int width, int height) {
    win.resize(width, height);
    QTRY_VERIFY(!win.narrow->resizing());
    settleLayout(&win, 60);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // 961 keeps the side panel; 960 stacks it under the canvas at the editor's width with no grip; widened, the
  // side and the user's width come back.
  void thePanelStacksUnderTheCanvasAt960() {
    MainWindow win(nullptr, false);
    resizeTo(win, 1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    resizeTo(win, 961, 800);
    win.editor->resizeDocks({win.selPanel}, {330}, Qt::Horizontal);
    settleLayout(&win, 60);
    const int sideWidth = win.selPanel->width();
    const int wideMinH = win.minimumSize().height();
    QCOMPARE(win.editor->dockWidgetArea(win.selPanel), Qt::RightDockWidgetArea);
    QCOMPARE(win.narrow->step(), stencil::support::WidthStep::WIDE);
    QVERIFY(!win.property("narrow960").toBool());
    QVERIFY(win.parts.dockChrome.panelGrip->isVisible());

    resizeTo(win, 960, 800);
    QVERIFY2(win.minimumSize().height() <= wideMinH + 12,
             "stacked, the canvas gives up the header's floor: the window's own floor barely moves");
    QCOMPARE(win.narrow->step(), stencil::support::WidthStep::TABLET);
    QVERIFY(win.property("narrow960").toBool());
    QCOMPARE(win.editor->dockWidgetArea(win.selPanel), Qt::BottomDockWidgetArea);
    QVERIFY2(win.selPanel->width() >= win.editor->width() - 2, "stacked, the panel spans the editor");
    QVERIFY2(!win.parts.dockChrome.panelGrip->isVisible(), "no drag handle under the canvas");
    QVERIFY(win.selPanel->widget()->isVisible());

    // The fold keeps the header (the tabs) and drops the list; the toggle opens it again.
    win.acts.panel->setChecked(false);
    settleLayout(&win, 60);
    QVERIFY(win.selPanel->isVisible());
    QVERIFY(!win.selPanel->widget()->isVisible());
    QVERIFY(win.narrow->panelFolded());
    QVERIFY(win.selPanel->property("panelFolded").toBool());
    QVERIFY(win.selPanel->height() < 80);
    QVERIFY2(win.selPanel->width() >= win.editor->width() - 2, "folded, the header still spans the editor");
    win.acts.panel->setChecked(true);
    settleLayout(&win, 60);
    QVERIFY(win.selPanel->widget()->isVisible());
    QVERIFY(!win.narrow->panelFolded());

    resizeTo(win, 1200, 800);
    QCOMPARE(win.editor->dockWidgetArea(win.selPanel), Qt::RightDockWidgetArea);
    QTRY_VERIFY2(qAbs(win.selPanel->width() - sideWidth) <= 1, "the user's side width is back");
    QVERIFY(win.parts.dockChrome.panelGrip->isVisible());
    QVERIFY(!win.property("narrow960").isValid());
  }

  // Folded while stacked, widening hides the panel as the side fold does; the chevron reopens it.
  void aFoldedStackedPanelWidensHidden() {
    MainWindow win(nullptr, false);
    resizeTo(win, 1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    resizeTo(win, 900, 800);
    win.acts.panel->setChecked(false);
    settleLayout(&win, 60);
    QVERIFY(win.narrow->panelFolded());
    resizeTo(win, 1200, 800);
    QVERIFY(win.selPanel->isHidden());
    QCOMPARE(win.editor->dockWidgetArea(win.selPanel), Qt::RightDockWidgetArea);
    QVERIFY(win.tools.panelReopenBtn->isVisible());
  }

  // Hidden while wide, narrowed it comes back folded under the canvas; its header chevron opens it, then folds it.
  void aHiddenPanelNarrowedUnfoldsFromItsChevron() {
    MainWindow win(nullptr, false);
    resizeTo(win, 1200, 1300);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    stencil::core::Line line;   // rows past the 64px floor, so the open height is its rows'
    for (int i = 0; i < 6; ++i) line.points.push_back({20.0 + 10 * i, 20.0});
    openLoaded(win)->setLines({line});
    win.canvas->selectLineByIndex(0);
    resizeTo(win, 900, 1300);
    const int openH = win.selPanel->height();
    resizeTo(win, 1200, 1300);
    win.acts.panel->setChecked(false);
    settleLayout(&win, 60);
    resizeTo(win, 900, 1300);
    QVERIFY(win.narrow->panelFolded());
    QVERIFY2(win.selPanel->width() >= win.editor->width() - 2,
             qPrintable(QStringLiteral("folded, it spans the editor: %1 of %2").arg(win.selPanel->width()).arg(win.editor->width())));
    emit win.selPanel->collapseRequested();
    settleLayout(&win, 60);
    QVERIFY2(!win.narrow->panelFolded(), "the folded header's chevron unfolds it");
    QVERIFY(win.selPanel->widget()->isVisible());
    QVERIFY(win.acts.panel->isChecked());
    QVERIFY2(qAbs(win.selPanel->height() - openH) <= 2,
             qPrintable(QStringLiteral("unfolded, it opens at its rows' height: %1, not %2").arg(win.selPanel->height()).arg(openH)));
    emit win.selPanel->collapseRequested();
    settleLayout(&win, 60);
    QVERIFY(win.narrow->panelFolded());
  }

  // One point stacked under the canvas still leaves room for three rows (user report: a single row showed).
  void theStackedPanelHasRoomForThreeRows() {
    MainWindow win(nullptr, false);
    resizeTo(win, 1200, 1300);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    stencil::core::Line line;
    line.points.push_back({20.0, 20.0});
    openLoaded(win)->setLines({line});
    win.canvas->selectLineByIndex(0);
    resizeTo(win, 900, 1300);
    auto* points = win.findChild<QTableWidget*>(QStringLiteral("pointsTable"));
    QVERIFY(points);
    QCOMPARE(points->rowCount(), 1);
    const int rowH = points->verticalHeader()->defaultSectionSize();
    QVERIFY2(win.selPanel->height() >= win.selPanel->sizeHint().height() + 2 * rowH - 1,
             qPrintable(QStringLiteral("%1px, hugging one row at %2").arg(win.selPanel->height()).arg(win.selPanel->sizeHint().height())));
    // Points drawn while it is open grow it to show them, as the browser's card grows.
    for (int i = 1; i < 6; ++i) line.points.push_back({20.0 + 10 * i, 20.0});
    win.canvas->setLines({line});
    win.canvas->selectLineByIndex(0);
    settleLayout(&win, 60);
    QCOMPARE(points->rowCount(), 6);
    QVERIFY2(points->viewport()->height() >= 6 * rowH - 1,
             qPrintable(QStringLiteral("%1px of rows, %2 per row").arg(points->viewport()->height()).arg(rowH)));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.narrowPanel.gui.moc"
