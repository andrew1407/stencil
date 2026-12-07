// MainWindow GUI e2e — The canvas context menu under creed and destiny is the browser's geometry (css/creed and
// css/destiny windows.css over components/contextMenu/contextMenu.css): rows on a 33px pitch, 11px separators, the
// label 43px in, its key the browser's 18px past it and the key's end 39px off the menu's edge.
#include "../../MainWindow.gui.hpp"
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  template <class F>
  static void withMenu(MainWindow& win, F look) {
    bool seen = false;
    QTimer::singleShot(0, [&] {
      QMenu* root = nullptr;
      for (int i = 0; i < 200 && !root; ++i) {
        root = qobject_cast<QMenu*>(QApplication::activePopupWidget());
        if (!root) QTest::qWait(10);
      }
      if (!root) return;
      settle([&] { return root->windowOpacity() >= 1.0; }, 600);
      QTest::qWait(150);
      seen = true;
      look(root);
      root->close();
    });
    win.parts.canvasMenu.showContextMenu(win.mapToGlobal(QPoint(400, 300)));
    QVERIFY2(seen, "the canvas menu never opened");
  }

  // The lit column runs of row `r` (a gap of 4 or less joins two runs), against the row's own ground.
  static QVector<QPair<int, int>> inkRuns(const QImage& img, const QRect& r) {
    const QColor ground = img.pixelColor(img.width() / 2, r.top() + 1);
    QVector<QPair<int, int>> runs;
    for (int x = 0; x < img.width(); ++x) {
      bool lit = false;
      for (int y = r.top() + 4; y < r.bottom() - 3 && !lit; ++y) {
        const QColor c = img.pixelColor(x, y);
        lit = std::abs(c.red() - ground.red()) + std::abs(c.green() - ground.green()) + std::abs(c.blue() - ground.blue()) > 90;
      }
      if (!lit) continue;
      if (!runs.isEmpty() && x - runs.last().second <= 5) runs.last().second = x;
      else runs.push_back({x, x});
    }
    return runs;
  }

  static void checkMenu(QMenu* m, const char* skin) {
    const QImage img = m->grab().toImage().scaled(m->size());
    QAction* last = nullptr;
    for (QAction* a : m->actions()) {
      if (!a->isVisible()) continue;
      const QRect r = m->actionGeometry(a);
      QCOMPARE(r.height(), a->isSeparator() ? 11 : 33);
      if (last) QCOMPARE(r.top(), m->actionGeometry(last).bottom() + 1);
      last = a;
    }
    QVERIFY2(m->actionGeometry(m->actions().first()).top() == 6, skin);   // a 1px rule and the 5px pad
    for (QAction* a : m->actions()) {
      if (!a->text().startsWith(QLatin1String("Stencil Script"))) continue;
      const auto runs = inkRuns(img, m->actionGeometry(a));
      QVERIFY2(runs.size() >= 4, skin);
      // runs: the rule, the icon, the label, … the arrow, the rule.
      const int label = runs[2].first, arrowEnd = runs[runs.size() - 2].second;
      QVERIFY2(std::abs(label - 43) <= 1, qPrintable(QString("%1: the label starts at %2").arg(skin).arg(label)));
      QVERIFY2(std::abs(m->width() - 1 - arrowEnd - 23) <= 2,
               qPrintable(QString("%1: the arrow ends %2px off the edge").arg(skin).arg(m->width() - 1 - arrowEnd)));
    }
    for (QWidget* chip : m->findChildren<QLabel*>(Qt::FindDirectChildrenOnly)) {
      if (!chip->isVisible()) continue;
      const QRect caps = chip->geometry().marginsRemoved(chip->contentsMargins());   // less the shake's slack
      QVERIFY2(std::abs(m->width() - caps.right() - 1 - 39) <= 2,
               qPrintable(QString("%1: a key ends %2px off the edge").arg(skin).arg(m->width() - caps.right() - 1)));
    }
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() { stencil::gui::fileStore::saveSkin({}); }

  void creedAndDestinyMenusAreTheBrowsers() {
    MainWindow win(nullptr, false);
    win.resize(1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.openPathFromOS(guiTestImage());
    QTRY_VERIFY(win.findChild<CanvasWidget*>()->hasImage());
    win.parts.theme.toggleCreed();
    QVERIFY(stencil::support::isCreed());
    withMenu(win, [](QMenu* m) { checkMenu(m, "creed"); });
    win.parts.theme.toggleDestiny();
    QVERIFY(stencil::support::isDestiny());
    withMenu(win, [](QMenu* m) { checkMenu(m, "destiny"); });
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.ctxMenuSkins.gui.moc"
