// MainWindow GUI e2e — The canvas menu's hosted pick rows (Image Filter's radios, Tooltip's checks) hover as its rows do,
// as the browser's .ctx-radio-item and .ctx-checkbox-item: the hovered face, the hovered words, the row's shimmer
// sweep and, in playstencil, the words' shine.
#include "../../MainWindow.gui.hpp"
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/playstencil/words.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  struct Hover { bool faced = false, lit = false, swept = false, shone = false, cleared = false; QColor words, rest; };

  // Opens Image Filter, hovers its Sepia row and leaves it again.
  static Hover hoverSepia(MainWindow& win) {
    Hover h;
    QTimer::singleShot(0, [&] {
      QMenu* root = nullptr;
      for (int i = 0; i < 200 && !root; ++i) {
        root = qobject_cast<QMenu*>(QApplication::activePopupWidget());
        if (!root) QTest::qWait(10);
      }
      if (!root) return;
      settle([&] { return root->windowOpacity() >= 1.0; }, 600);
      QAction* filterAct = nullptr;
      for (QAction* a : root->actions()) if (a->text().startsWith(QLatin1String("Image Filter"))) filterAct = a;
      QMenu* sub = filterAct ? filterAct->menu() : nullptr;
      if (!sub) { root->close(); return; }
      root->setActiveAction(filterAct);
      QTest::keyClick(root, Qt::Key_Right);
      settle([&] { return sub->isVisible() && sub->windowOpacity() >= 1.0; }, 1000);
      QTest::qWait(100);
      QRadioButton* sepia = nullptr;
      for (QRadioButton* r : sub->findChildren<QRadioButton*>()) if (r->property("filterValue") == "sepia") sepia = r;
      QWidget* row = sepia ? sepia->parentWidget() : nullptr;
      QWidget* band = sub->findChild<QWidget*>(QStringLiteral("menuShimmerOverlay"));
      if (!row || !band) { root->close(); return; }
      const QImage before = row->grab().toImage();
      h.rest = sepia->palette().color(QPalette::WindowText);
      QEnterEvent enter(QPointF(20, 5), row->mapTo(sub, QPointF(20, 5)), row->mapToGlobal(QPointF(20, 5)));
      QCoreApplication::sendEvent(row, &enter);   // a sweep's first frame lands at once (ShimmerOverlay startSweep)
      const QVariant sweep = band->property("sweepProgress");
      h.swept = sweep.isValid() && sweep.toReal() >= 0.0;
      settle([&] { return band->property("sweepProgress").toReal() < 0.0; }, 1500);
      const QImage after = row->grab().toImage();
      keepForCompare(sub->grab().toImage(), QStringLiteral("pickRow_%1.png").arg(int(stencil::support::skin())));
      h.faced = after.pixelColor(4, after.height() / 2) != before.pixelColor(4, before.height() / 2);
      h.lit = sepia->property("menuRowHot").toBool();
      h.words = sepia->palette().color(QPalette::WindowText);
      h.shone = !stencil::support::playStencilWordShadow(sepia).isEmpty();
      QEvent leave(QEvent::Leave);
      QCoreApplication::sendEvent(row, &leave);
      h.cleared = !sepia->property("menuRowHot").toBool() && sepia->palette().color(QPalette::WindowText) == h.rest;
      root->close();
    });
    win.parts.canvasMenu.showContextMenu(win.mapToGlobal(QPoint(400, 300)));
    return h;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() { stencil::gui::fileStore::saveSkin({}); }

  void filterRadiosHoverAsMenuRows() {
    const auto motion = withMotion();   // the sweep honours motionReduced(), which is on here
    struct Case { const char* word; bool sweeps; QColor words; };
    for (const Case& c : {Case{"", true, QColor()}, Case{"webcore", false, QColor("#ffffff")}, Case{"playstencil", true, QColor()}}) {
      MainWindow win(nullptr, false);
      win.resize(1200, 800);
      win.show();
      QVERIFY(QTest::qWaitForWindowExposed(&win));
      win.openPathFromOS(guiTestImage());
      QTRY_VERIFY(win.findChild<CanvasWidget*>()->hasImage());
      dress(win, c.word);
      const Hover h = hoverSepia(win);
      const QString skin = *c.word ? QString::fromLatin1(c.word) : QStringLiteral("plain");
      QVERIFY2(h.lit, qPrintable(skin + ": the hovered row never lit"));
      QVERIFY2(h.faced, qPrintable(skin + ": the hovered row wore no hovered face"));
      QVERIFY2(h.swept == c.sweeps, qPrintable(skin + (c.sweeps ? ": no shimmer swept the row" : ": a still skin's row swept")));
      if (c.words.isValid()) QVERIFY2(h.words == c.words, qPrintable(skin + ": the hovered words are " + h.words.name()));
      if (stencil::support::isPlayStencil()) QVERIFY2(h.shone, "playstencil: the hovered row's words never shone");
      QVERIFY2(h.cleared, qPrintable(skin + ": leaving the row kept its hovered look"));
    }
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.ctxPickRows.gui.moc"
