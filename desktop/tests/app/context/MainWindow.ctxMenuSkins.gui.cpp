// MainWindow GUI e2e — The canvas context menu under creed and destiny is the browser's geometry (css/creed and
// css/destiny windows.css over components/contextMenu/contextMenu.css): rows on a 33px pitch, 11px separators, the
// label 43px in, its key the browser's 18px past it and the key's end 39px off the menu's edge.
#include "../../MainWindow.gui.hpp"
#include "../../../src/support/tip/SnappyTooltipStyle.hpp"
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"
#include "menuIconColumn.hpp"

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
      // tiles.css .ctx-item: 30px, 36 round a row's keys (stood in as the label's "\t").
      QCOMPARE(r.height(), a->isSeparator() ? 11 : a->text().contains('\t') ? 36 : 30);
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
  // The app wears its own style (main.cpp): a menu's icon column is its, never offscreen Fusion's.
  // The cocoa app's 13pt is 13px; offscreen's 96 dpi would draw it at 17, and the browser's rows are measured in it.
  void initTestCase() {
    prepareGuiTestCase();
    stencil::support::installAppStyle("Fusion");
    QFont f = QApplication::font();
    f.setPixelSize(13);
    QApplication::setFont(f);
  }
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

  // A keyed row's lifted font is the menu's alone: the toolbar's Start key on the same action kept growing 5px and every
  // row under it, the canvas too, stepped down while the menu stood open.
  void openingTheMenuMovesNothingUnderIt() {
    MainWindow win(nullptr, false);
    win.resize(1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.openPathFromOS(guiTestImage());
    QTRY_VERIFY(win.findChild<CanvasWidget*>()->hasImage());
    QTest::qWait(300);
    auto* canvas = win.findChild<CanvasWidget*>();
    const QRect before(canvas->mapTo(&win, QPoint(0, 0)), canvas->size());
    const QSize start = win.tools.startDrawBtn->size();
    QRect during;
    QSize startDuring;
    withMenu(win, [&](QMenu*) {
      during = QRect(canvas->mapTo(&win, QPoint(0, 0)), canvas->size());
      startDuring = win.tools.startDrawBtn->size();
    });
    QCOMPARE(startDuring, start);
    QCOMPARE(during, before);
  }

  // Each icon-row popup on its browser twin's rows in any skin: the glyph's box the rim, menu pad and row pad in, the
  // words the glyph and the gap past it (aqua: a sideless menu, 12px rows).
  void iconMenusSitOnTheirBrowserRows() {
    using namespace stencil::gui;
    for (const char* skin : {"", "playstencil", "someFruitCompany"}) {
      MainWindow win(nullptr, false);
      win.resize(1200, 800);
      win.show();
      QVERIFY(QTest::qWaitForWindowExposed(&win));
      dress(win, skin);
      const bool aqua = stencil::support::skinTraits().hasGlassMenus;
      for (const IconMenuRows rows : {CHAT_MORE_ROWS, CHAT_ROW_ROWS, PROJECT_ROWS}) {
        QMenu menu(&win);
        QPixmap square(rows.glyph * 2, rows.glyph * 2);
        square.setDevicePixelRatio(2);
        square.fill(Qt::magenta);
        menu.addAction(QIcon(square), QStringLiteral("Wwwww"));
        compactIconMenu(menu, rows);
        menu.popup(win.mapToGlobal(QPoint(300, 200)));
        QTRY_VERIFY(menu.isVisible());
        QTest::qWait(150);
        const QImage g = menu.grab().toImage().convertToFormat(QImage::Format_ARGB32);
        const int y = menu.actionGeometry(menu.actions().first()).center().y();
        int box = -1, words = -1;
        for (int x = 0; x < g.width() && box < 0; ++x) if (g.pixelColor(x, y) == QColor(Qt::magenta)) box = x;
        const int ground = g.pixelColor(box + rows.glyph + 2, menu.actionGeometry(menu.actions().first()).top() + 1).lightness();
        for (int x = box + rows.glyph; x < g.width() && words < 0; ++x)
          for (int yy = y - 5; yy <= y + 5 && words < 0; ++yy)
            if (std::abs(g.pixelColor(x, yy).lightness() - ground) > 60) words = x;
        const int want = aqua ? 1 + 12 : 1 + rows.pad + rows.padL;
        const QString at = QString("%1 %2px rows: glyph at %3 (want %4), words at %5 (want %6)").arg(skin).arg(rows.glyph)
                               .arg(box).arg(want).arg(words).arg(want + rows.glyph + rows.gap);
        QVERIFY2(box == want, qPrintable(at));
        QVERIFY2(std::abs(words - (want + rows.glyph + rows.gap)) <= 1, qPrintable(at));
        menu.hide();
      }
      if (*skin) dress(win, skin);
    }
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.ctxMenuSkins.gui.moc"
