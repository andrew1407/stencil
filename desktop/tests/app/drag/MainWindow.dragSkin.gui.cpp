// MainWindow GUI e2e — A drag under a skin (support/drag/dragOverlays, dropGlow; browser twins css/<skin>/tokens.css
// --drag-accent / --drag-shard and ui/drag/look/wear.js): creed's targets ring and shower in its gold, and the
// ghost is the control as the skin paints it in place, the round lens on nothing, no window ground at its corners.
#include "../../MainWindow.gui.hpp"
#include "../../MainWindowSkin.gui.hpp"
#include "iconDragGui.hpp"
#include "iconDrag.hpp"
#include "dragOverlays.hpp"
#include "dragDust.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void creedDragsInItsGoldAndTheGhostIsItsLens() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win));
    settleLayout(&win, 150);
    QWidget* fit = win.buttonForAction(win.acts.fit);
    QVERIFY(fit);
    QVERIFY2(!stencil::support::skinDragInk(false).isValid(), "the plain look sets no drag colour: the dust's stand");
    dress(win, "stencilcreed");
    settleLayout(&win, 200);
    QCOMPARE(stencil::support::skinDragInk(false).name(), QStringLiteral("#e3d07a"));   // --cr-gold
    QCOMPARE(stencil::support::skinDragInk(true).name(), QStringLiteral("#f6eebd"));    // --cr-gold-hi
    QCOMPARE(stencil::support::dragAccent(fit).name(), QStringLiteral("#e3d07a"));
    liftIcon(fit);
    stencil::support::DragGhost* ghost = nullptr;
    for (QWidget* w : win.findChildren<QWidget*>())
      if (auto* g = dynamic_cast<stencil::support::DragGhost*>(w)) ghost = g;
    QVERIFY(ghost);
    QImage img(ghost->size(), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    ghost->render(&img, QPoint(), QRegion(), QWidget::DrawChildren);
    const QPoint faceCorner(ghost->width() / 2 - ghost->faceSize().width() / 2 + 1,
                            ghost->height() / 2 - ghost->faceSize().height() / 2 + 1);
    QVERIFY2(qAlpha(img.pixel(faceCorner)) < 128, "the lens's corner shows through: no square of window ground");
    QVERIFY2(qAlpha(img.pixel(ghost->rect().center())) > 128, "…while its face is there");
    dropIcon(fit, iconCentre(fit));
    QTest::qWait(100);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.dragSkin.gui.moc"
