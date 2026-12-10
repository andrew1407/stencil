// MainWindow GUI e2e — The canvas context menu is the browser's size (css/components/contextMenu/contextMenu.css
// #ctx-menu and its skins): as wide as its widest row's content and no wider, the shortcut column no wider than its
// widest key, a row every 33px, and a separator that is only a gap.
#include "../../MainWindow.gui.hpp"
#include "../../../src/support/tip/SnappyTooltipStyle.hpp"
#include "skinPrefs.hpp"
#include "AppTooltip.hpp"
#include "../../../src/support/vice/inks.hpp"

#include <QDir>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  // Opens the canvas menu, hands it to `look` while it is up, then closes it.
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

  struct Row { QRect rect; QRect chip; QString label; };

  // The chipped rows of `m`, each with its keycaps' rectangle: the chip less the slack its shake moves in.
  static QVector<Row> chippedRows(QMenu* m) {
    QVector<Row> rows;
    QList<QWidget*> chips;
    for (QWidget* w : m->findChildren<QWidget*>(Qt::FindDirectChildrenOnly))
      if (w->isVisible() && !w->isWindow() && qobject_cast<QLabel*>(w)) chips << w;
    for (QAction* a : m->actions()) {
      const QRect r = m->actionGeometry(a);
      for (QWidget* c : chips)
        if (r.contains(c->geometry().center())) rows.push_back({r, c->geometry().marginsRemoved(c->contentsMargins()), a->text().left(a->text().indexOf('\t')).trimmed()});
    }
    return rows;
  }

  static void openOn(MainWindow& win, bool vice) {
    if (vice != support::isVice()) win.parts.theme.toggleVice(vice);
    QCOMPARE(support::isVice(), vice);
  }

  // The widest row's label and key the browser's 18px apart (.ctx-item's 8px gap, .ctx-hotkey's 10px pad, every skin),
  // and the key the skin's own inset off the edge: the menu
  // carries no dead band. Ink is read off the grab: the label's last lit column left of the chip.
  static void checkWidth(QMenu* m, int rightInset) {
    const QVector<Row> rows = chippedRows(m);
    QVERIFY(!rows.isEmpty());
    const QImage img = m->grab().toImage().scaled(m->size());
    int tightest = INT_MAX;
    for (const Row& r : rows) {
      const QColor ground = img.pixelColor(r.chip.left() - 2, r.rect.top() + 1);
      int inkEnd = -1;
      for (int x = r.rect.left() + 20; x < r.chip.left(); ++x)
        for (int y = r.rect.top() + 4; y < r.rect.bottom() - 3; ++y) {
          const QColor c = img.pixelColor(x, y);
          if (std::abs(c.red() - ground.red()) + std::abs(c.green() - ground.green()) + std::abs(c.blue() - ground.blue()) > 60)
            inkEnd = x;
        }
      tightest = std::min(tightest, r.chip.left() - inkEnd - 1);
      QVERIFY2(rightInset < 0 || std::abs(m->width() - r.chip.right() - 1 - rightInset) <= 4,
               qPrintable(QString("%1: the key ends %2px from the edge").arg(r.label).arg(m->width() - r.chip.right() - 1)));
    }
    QVERIFY2(std::abs(tightest - 18) <= 2,
             qPrintable(QString("%1: the widest row's label stops %2px short of its key").arg(support::skinFace()).arg(tightest)));
  }

  static void shoot(QMenu* m, const char* name) {
    const QByteArray dir = qgetenv("STENCIL_TIP_SHOTS");
    if (!dir.isEmpty()) m->grab().save(QDir(QString::fromUtf8(dir)).filePath(QString("ctxmenu-%1-desktop.png").arg(name)));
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

  // Vice: a check box's ink and its label's 7px apart, as the browser's .ctx-check beside its 8px-gapped label
  // (measured there ink to ink). The box keeps its place; only the label had sat 4px too far out.
  void viceCheckSitsTheBrowsersGapFromItsLabel() {
    MainWindow win(nullptr, false);
    showWithImage(win);
    openOn(win, true);
    int checked = 0;
    withMenu(win, [&](QMenu* m) {
      const QImage img = m->grab().toImage().scaled(m->size());
      for (QAction* a : m->actions()) {
        if (!a->isCheckable() || !a->isVisible()) continue;
        const QRect r = m->actionGeometry(a);
        const QColor ground = img.pixelColor(r.left() + 2, r.top() + 2);
        const auto lit = [&](int x) {
          for (int y = r.top() + 3; y < r.bottom() - 2; ++y) {
            const QColor c = img.pixelColor(x, y);
            if (std::abs(c.red() - ground.red()) + std::abs(c.green() - ground.green()) + std::abs(c.blue() - ground.blue()) > 90) return true;
          }
          return false;
        };
        int x = r.left();
        while (x < r.right() && !lit(x)) ++x;
        while (x < r.right() && lit(x)) ++x;
        const int boxEnd = x - 1;
        while (x < r.right() && !lit(x)) ++x;
        QVERIFY2(std::abs(x - boxEnd - 1 - 7) <= 1, qPrintable(QString("%1: %2px from box to label").arg(a->text()).arg(x - boxEnd - 1)));
        ++checked;
      }
    });
    QVERIFY(checked > 0);
  }

  void viceMenuIsTheBrowsers() {
    MainWindow win(nullptr, false);
    showWithImage(win);
    openOn(win, true);
    withMenu(win, [&](QMenu* m) {
      shoot(m, "vice");
      // windows.css: the key 8px before the 12px arrow slot, the 14px pad, rows 4px in, a 3px rim.
      checkWidth(m, 8 + 12 + 14 + 4 + 3);
      const QImage img = m->grab().toImage();
      const qreal dpr = img.devicePixelRatio();
      QAction* last = nullptr;
      for (QAction* a : m->actions()) {
        if (!a->isVisible()) continue;
        const QRect r = m->actionGeometry(a);
        if (a->isSeparator()) {
          QCOMPARE(r.height(), 11);
          const int y = int((r.center().y()) * dpr);
          const QColor ground = img.pixelColor(int((r.left() + 2) * dpr), y);
          for (int x = r.left() + 10; x < r.right() - 10; ++x)
            QVERIFY2(img.pixelColor(int(x * dpr), y) == ground, qPrintable(QString("a rule at x %1").arg(x)));
        } else {
          QCOMPARE(r.height(), 33);
          if (last && !last->isSeparator()) QCOMPARE(r.top() - m->actionGeometry(last).top(), 33);
        }
        last = a;
      }
      // The keys sit on the label's baseline, 1px over it as the browser's do (no descender in "fit to window", "0").
      const Row fit = chippedRows(m).first();
      const auto inkBottom = [&](int x0, int x1) {
        int bottom = -1;
        for (int y = fit.rect.top(); y <= fit.rect.bottom(); ++y)
          for (int x = x0; x < x1; ++x) {
            const QColor c = img.pixelColor(int(x * dpr), int(y * dpr));
            if (c.red() > 200 && c.blue() > 120 && c.green() < 200) { bottom = y; break; }
          }
        return bottom;
      };
      const int label = inkBottom(fit.rect.left() + 30, fit.chip.left() - 4), key = inkBottom(fit.chip.left(), fit.chip.right());
      // A ticked row's box is the vice check box (windows.css .ctx-check): filled pink (a 14px square's worth), not a rim.
      for (QAction* a : m->actions())
        if (a->isCheckable() && a->isChecked() && a->text().startsWith(QLatin1String("Show Points"))) {
          const QRect r = m->actionGeometry(a);
          const QColor pink = support::viceTokensNow().pink;
          int lit = 0;
          for (int y = r.top(); y <= r.bottom(); ++y)
            for (int x = r.left() + 8; x < r.left() + 34; ++x) {
              const QColor c = img.pixelColor(int(x * dpr), int(y * dpr));
              lit += std::abs(c.red() - pink.red()) + std::abs(c.green() - pink.green()) + std::abs(c.blue() - pink.blue()) < 40;
            }
          QVERIFY2(lit >= 120, qPrintable(QString("a ticked box is filled pink: %1 pink pixels").arg(lit)));
          const QByteArray dir = qgetenv("STENCIL_TIP_SHOTS");
          if (!dir.isEmpty()) img.copy(QRect(r.topLeft() * dpr, r.size() * dpr)).save(QDir(QString::fromUtf8(dir)).filePath("ctxcheck-vice-desktop.png"));
        }
      QVERIFY2(std::abs(label - key - 1) <= 1, qPrintable(QString("the key's foot %1px over the label's").arg(label - key)));
    });
  }

  void defaultMenuHasNoDeadSpace() {
    MainWindow win(nullptr, false);
    showWithImage(win);
    openOn(win, false);
    withMenu(win, [&](QMenu* m) {
      shoot(m, "default");
      // menus.qss: the 26px right pad, 2px row margins, the 5px menu pad and a 1px rim.
      checkWidth(m, 14 + 12 + 8 + 4 + 1);   // contextMenu.css: the pad, the arrow slot and its gap, the row's margin, the rim
    });
  }

  // Each skin keeps its own pads; none carries a dead band between the widest label and its key.
  void everySkinHasNoDeadSpace() {
    MainWindow win(nullptr, false);
    showWithImage(win);
    auto& t = win.parts.theme;
    for (auto toggle : {&stencil::gui::ThemePainter::toggleWebcore, &stencil::gui::ThemePainter::toggleAqua, &stencil::gui::ThemePainter::toggleRetrowave}) {
      (t.*toggle)(false);
      withMenu(win, [&](QMenu* m) { shoot(m, support::isAqua() ? "aqua" : support::isWebcore() ? "webcore" : "retrowave"); checkWidth(m, -1); });
      (t.*toggle)(false);
    }
  }

 private:
  static void showWithImage(MainWindow& win) {
    win.resize(1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.openPathFromOS(guiTestImage());
    QTRY_VERIFY(win.findChild<CanvasWidget*>()->hasImage());
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.ctxMenuSize.gui.moc"
