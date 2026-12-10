// MainWindow GUI e2e — A row menu's Remove row wears the browser's inks in every skin (rowMenu.css .is-danger and
// each skin's windows.css / glow.css / menus.css): its words at rest, and its words and glyph under the pointer.
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"
#include "theme.hpp"
#include "iconSet.hpp"
#include "menuIconColumn.hpp"
#include "../../../src/support/menu/menuDangerRow.hpp"

#include <QMenu>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // The ink farthest from the row's ground between x0 and x1: a glyph's or a word's stroke.
  static QColor inkIn(const QImage& g, const QRect& r, int x0, int x1) {
    const QColor bg = g.pixelColor(r.left() + 4, r.center().y());
    QColor best = bg;
    int far = 0;
    for (int x = x0; x < x1; ++x)
      for (int y = r.top() + 3; y < r.bottom() - 2; ++y) {
        const QColor c = g.pixelColor(x, y);
        const int d = std::abs(c.red() - bg.red()) + std::abs(c.green() - bg.green()) + std::abs(c.blue() - bg.blue());
        if (d > far) far = d, best = c;
      }
    return best;
  }
  static bool near(const QColor& a, const QColor& b) {
    return std::abs(a.red() - b.red()) + std::abs(a.green() - b.green()) + std::abs(a.blue() - b.blue()) <= 40;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); stencil::gui::fileStore::saveSkin(QString(), nullptr); }

  void removeWearsTheBrowsersInks_data() {
    QTest::addColumn<QString>("word");
    QTest::addColumn<QString>("rest");   // the words at rest; "" where the theme's danger stands
    QTest::addColumn<QString>("hotWords");
    QTest::addColumn<QString>("hotGlyph");
    QTest::newRow("plain") << "" << "" << "#ffffff" << "#ffffff";
    QTest::newRow("playstencil") << "playstencil" << "#ff7a7a" << "#ffffff" << "#ffffff";
    QTest::newRow("feelstencil") << "feelstencil" << "#c62828" << "#ffffff" << "#ffffff";
    QTest::newRow("aqua") << "someFruitCompany" << "#000000" << "#ffffff" << "#ffffff";
    QTest::newRow("webcore") << "webcore" << "#000000" << "#ffffff" << "#ffffff";
    QTest::newRow("creed") << "stencilCreed" << "#f2b0a2" << "#fbf4cf" << "#fbf4cf";
    QTest::newRow("destiny") << "lookOfDestiny" << "#d88e8b" << "#ffffff" << "#ffffff";
    QTest::newRow("retrowave") << "retrowave" << "#f4ecff" << "#ffd6e0" << "#ff3b6b";
    QTest::newRow("vice") << "bewisenovice" << "#ff8fc4" << "#f4f1f7" << "#f4f1f7";
  }
  void removeWearsTheBrowsersInks() {
    QFETCH(QString, word);
    QFETCH(QString, rest);
    QFETCH(QString, hotWords);
    QFETCH(QString, hotGlyph);
    MainWindow win(nullptr, false);
    QVERIFY(shown(win));
    const QByteArray typed = word.toLatin1();
    dress(win, typed.constData());
    {   // built as ProjectsRowMenu builds it
      QMenu menu(&win);
      const QColor danger = stencil::gui::themePalette(win.palette().color(QPalette::Window).lightness() < 128).danger;
      menu.addAction(stencil::gui::themedIcon("calendar", win.palette().color(QPalette::WindowText), 15), "Set expiration");
      QAction* rm = menu.addAction(stencil::gui::themedIcon("trash", danger, 15), "Remove");
      stencil::gui::compactIconMenu(menu);
      support::markDangerRow(menu, rm, danger);
      support::markAccentRows(menu, stencil::gui::onAccentInk(win.palette().color(QPalette::Highlight)), rm);
      menu.popup(win.mapToGlobal(QPoint(300, 300)));
      QTRY_VERIFY(menu.isVisible());
      QTest::qWait(300);
      const QRect r = menu.actionGeometry(rm);
      const QColor atRest = inkIn(menu.grab().toImage().scaled(menu.size()), r, r.left() + 36, r.left() + 90);
      menu.setActiveAction(rm);
      QTest::qWait(300);
      const QImage hot = menu.grab().toImage().scaled(menu.size());
      const QColor words = inkIn(hot, r, r.left() + 36, r.left() + 90), glyph = inkIn(hot, r, r.left() + 6, r.left() + 32);
      const QString at = QString("rest %1, hovered words %2 glyph %3").arg(atRest.name(), words.name(), glyph.name());
      QVERIFY2(rest.isEmpty() || near(atRest, QColor(rest)), qPrintable(at));
      QVERIFY2(near(words, QColor(hotWords)) && near(glyph, QColor(hotGlyph)), qPrintable(at));
      menu.close();
    }
    dress(win, typed.constData());
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.dangerRows.gui.moc"
