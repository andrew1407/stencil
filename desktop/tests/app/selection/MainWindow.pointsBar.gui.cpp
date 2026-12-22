// MainWindow GUI e2e — A point added to a list that fits shows no scrollbar, not even for the one pass the panel
// takes to grow round the new row (selectionPanelParts.hpp FitTable); a list past the panel's room keeps its bar
// steady while it grows. A row's bin keeps its own icon size, and creed's lights under the pointer as the toolbar's does.
#include "../../MainWindow.gui.hpp"
#include "../../MainWindowSkin.gui.hpp"
#include <QScrollBar>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // Grows the selected line one point at a time to `last` points; per step, the passes its bar was seen in.
  static QVector<int> grow(MainWindow& win, int last) {
    CanvasWidget* canvas = openLoaded(win);
    auto* points = win.findChild<QTableWidget*>(QStringLiteral("pointsTable"));
    stencil::core::Line line;
    line.points = {{20, 20}};
    line.color = "#ff0000";
    canvas->setLines({line});
    canvas->selectLineByIndex(0);
    QTest::qWait(300);
    QVector<int> seen;
    for (int k = 2; k <= last; ++k) {
      line.points.push_back({20.0 + 10 * k, 20.0 + 7 * k});
      canvas->setLines({line});
      canvas->selectLineByIndex(0);
      int on = 0;
      for (int i = 0; i < 40; ++i) {
        QCoreApplication::processEvents();
        on += points->verticalScrollBar()->isVisible();
        QTest::qWait(5);
      }
      seen << on;
    }
    return seen;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aListThatFitsNeverFlashesItsBar() {
    MainWindow win(nullptr, false);
    win.resize(1400, 1000);
    const QVector<int> seen = grow(win, 8);
    for (int k = 0; k < seen.size(); ++k)
      QVERIFY2(seen[k] == 0, qPrintable(QString("point %1: the bar showed for %2 passes").arg(k + 2).arg(seen[k])));
  }

  void aListPastItsRoomKeepsItsBar() {
    MainWindow win(nullptr, false);
    win.resize(1000, 600);
    const QVector<int> seen = grow(win, 24);
    QVERIFY2(seen.last() == 40, qPrintable(QString("the last point's bar showed for %1 of 40 passes").arg(seen.last())));
  }

  // The bin draws in its own 16px box: the 17px every button took for the browser's worded keys is not a row glyph's.
  void aRowBinKeepsItsOwnIconSize() {
    MainWindow win(nullptr, false);
    win.resize(1400, 1000);
    grow(win, 2);
    QPushButton* bin = nullptr;
    for (QPushButton* b : win.findChildren<QPushButton*>(QStringLiteral("pointDelBtn"))) if (b->isVisible()) bin = b;
    QVERIFY(bin);
    QCOMPARE(bin->iconSize(), QSize(16, 16));
  }

  // ground.css .del-pt-btn:hover: the pale red glyph turns gold in a gold glow; a push button never drew its Active art (user report).
  void aCreedRowBinLightsUnderThePointer() {
    MainWindow win(nullptr, false);
    win.resize(1400, 1000);
    grow(win, 2);
    win.parts.theme.toggleCreed();
    QTest::qWait(200);
    QPushButton* bin = nullptr;
    for (QPushButton* b : win.findChildren<QPushButton*>(QStringLiteral("pointDelBtn"))) if (b->isVisible()) bin = b;
    QVERIFY(bin);
    const auto glyph = [&] {
      const QImage im = bin->grab().toImage();
      int gold = 0;
      for (int y = im.height() / 3; y < im.height() * 2 / 3; ++y)
        for (int x = im.width() / 3; x < im.width() * 2 / 3; ++x) {
          const QColor c(im.pixel(x, y));
          gold += c.red() > 200 && c.green() > 180 && c.red() - c.blue() > 70;   // --cr-gold, not the rest's pale red
        }
      return gold;
    };
    QCOMPARE(glyph(), 0);
    bin->setAttribute(Qt::WA_UnderMouse, true);
    QEnterEvent enter(QPointF(4, 4), QPointF(), QPointF());
    QCoreApplication::sendEvent(bin, &enter);
    QTest::qWait(60);
    QTRY_VERIFY2(glyph() > 0, "the hovered bin's glyph is gold");
    bin->setAttribute(Qt::WA_UnderMouse, false);
    win.parts.theme.toggleCreed();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.pointsBar.gui.moc"
