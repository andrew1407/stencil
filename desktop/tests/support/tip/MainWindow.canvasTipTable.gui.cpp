// MainWindow GUI e2e — The canvas hover tooltip is the browser's table in every skin (js/ui/tip/tooltip.js show /
// showLine over css/components/controls.css .tooltip-table): Coordinate | X | Y for a point, # | Pixel | Page for a
// line (Point | … with Start, End and the Shift hint past two points), each cell in its skin's --bg-tt-* tokens.
#include "../../MainWindow.gui.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/theme/themeTokens.hpp"
#include "../../../src/support/vice/inks.hpp"
#include "../../../src/support/retrowave/tokens.hpp"
#include "../../../src/support/webcore/stylesheet.hpp"
#include "../../../src/support/aqua/sheet.hpp"

#include <QDir>

namespace support = stencil::support;
using stencil::gui::TipLayout;
using stencil::gui::TipLook;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  struct Want { QColor th, td, thInk, tdInk, grid; };
  // The browser's values for each skin, read from each skin's own token table (tokens.css twins).
  static Want wanted(bool dark) {
    if (support::isVice()) {
      const support::ViceTokens& v = support::viceTokensNow();
      return {v.black, v.night, v.pink, v.ink, v.pink};
    }
    if (support::isRetrowave()) {
      const support::RetrowaveTokens& r = support::retrowaveTokensNow(dark);
      return {r.raise, r.deep, r.a, r.ink, r.a};
    }
    if (support::isWebcore()) {
      const auto wc = [dark](const char* n) { return support::webcoreToken(n, dark); };
      return {wc("--wc-face"), wc("--wc-tip-bg"), wc("--wc-tip-ink"), wc("--wc-tip-ink"), wc("--wc-dark")};
    }
    if (support::isAqua())
      return {support::aquaToken("--bg-tt-th", dark), support::aquaToken("--bg-tt-td", dark),
              support::aquaToken("--text-tt-header", dark), support::aquaToken("--text-tooltip", dark),
              support::aquaToken("--border-tooltip", dark)};
    const auto t = [dark](const char* n) { return stencil::gui::themeToken(n, dark); };
    return {t("--bg-tt-th"), t("--bg-tt-td"), t("--text-tt-header"), t("--text-tooltip"), t("--border-tooltip")};
  }
  static bool near(QRgb a, const QColor& b, int tol = 3) {
    return std::abs(qRed(a) - b.red()) <= tol && std::abs(qGreen(a) - b.green()) <= tol && std::abs(qBlue(a) - b.blue()) <= tol;
  }
  // How many pixels of `cell` carry `ink`: the words are painted in it.
  static int inked(const QImage& img, const QRect& cell, const QColor& ink) {
    int n = 0;
    for (int y = cell.top(); y <= cell.bottom(); ++y)
      for (int x = cell.left(); x <= cell.right(); ++x) n += near(img.pixel(x, y), ink, 40);
    return n;
  }
  static void wear(MainWindow& win, const QString& skin) {
    auto& t = win.parts.theme;
    if (support::isWebcore()) t.toggleWebcore(false);
    if (support::isAqua()) t.toggleAqua(false);
    if (support::isRetrowave()) t.toggleRetrowave(false);
    if (support::isVice()) t.toggleVice(false);
    if (skin == "webcore") t.toggleWebcore(false);
    if (skin == "aqua") t.toggleAqua(false);
    if (skin == "retrowave") t.toggleRetrowave(false);
    if (skin == "vice") t.toggleVice(false);
  }
  // The table up, painted, and every cell in its skin's colours.
  static void checkTable(MainWindow& win, const QString& name) {
    auto* tip = win.overlays.tooltip;
    tip->showAt(win.mapToGlobal(QPoint(300, 300)));
    QTRY_VERIFY(tip->isVisible());
    const TipLayout& lay = tip->tableLayout();
    const Want want = wanted(support::skinDark());
    const TipLook& look = tip->tableLook();
    QCOMPARE(look.th, want.th);
    QCOMPARE(look.td, want.td);
    QCOMPARE(look.thInk, want.thInk);
    QCOMPARE(look.tdInk, want.tdInk);
    QCOMPARE(look.grid, want.grid);
    QCOMPARE(look.font.pixelSize(), 15);
    QCOMPARE(lay.rowH, QFontMetrics(look.font).height() + 16);   // 8px above and below
    const QImage img = tip->grab().toImage();
    const QString dir = qEnvironmentVariable("STENCIL_TIP_SHOTS");
    if (!dir.isEmpty()) img.save(QDir(dir).filePath(QStringLiteral("tooltip-%1-desktop.png").arg(name)));
    const QRect th = lay.cell(0, 1), td = lay.cell(1, 1);   // the middle column: clear of the box's rounded corners
    QVERIFY2(near(img.pixel(th.topLeft() + QPoint(1, 1)), want.th), qPrintable(name + ": the header cell's ground"));
    QVERIFY2(near(img.pixel(td.topLeft() + QPoint(1, 1)), want.td), qPrintable(name + ": a body cell's ground"));
    QVERIFY2(near(img.pixel(th.topLeft() - QPoint(0, 1)), want.grid), qPrintable(name + ": the grid over the header"));
    QVERIFY2(near(img.pixel(QPoint(td.left() - 1, td.center().y())), want.grid), qPrintable(name + ": the grid between cells"));
    // The box closes on the grid's last line: the table's bottom line is drawn, not cut off.
    QVERIFY2(near(img.pixel(QPoint(td.center().x(), lay.table.bottom())), want.grid), qPrintable(name + ": the grid's bottom line"));
    QVERIFY2(inked(img, th, want.thInk) > 10, qPrintable(name + ": the header's words in --text-tt-header"));
    QVERIFY2(inked(img, td, want.tdInk) > 10, qPrintable(name + ": a body cell's words in --text-tooltip"));
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() { stencil::gui::fileStore::saveSkin({}); }

  void theHoverTooltipIsTheBrowsersTableInEverySkin() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.settings.themeMode = QStringLiteral("dark");   // the browser captures' look, so the two set side by side
    win.settings.accentColor = QStringLiteral("pink");
    win.applySettings(win.settings, /*persist=*/false);
    auto* tip = win.overlays.tooltip;
    for (const QString skin : {"default", "aqua", "retrowave", "webcore", "vice"}) {
      wear(win, skin);
      tip->setTable({{"Coordinate", "X", "Y"}, {{"Pixel", "394", "34"}, {"Page (in)", "6.41", "0.56"}, {"To edge (in)", "2.09", "10.44"}}});
      checkTable(win, "point-" + skin);
      QCOMPARE(tip->tableLayout().cols.size(), 3);
      stencil::gui::TipTable line{{"Point", "Pixel", "Page (in)"},
                                  {{"Start", "394, 34 px", "6.41, 0.56 in"}, {"End", "512, 300 px", "8.33, 4.88 in"}}, 12};
      tip->setTable(line);
      checkTable(win, "line-" + skin);
      QVERIFY2(!tip->tableLayout().hint.isEmpty(), "past two points the Shift hint follows the table");
      QVERIFY(tip->tableLayout().hint.top() > tip->tableLayout().table.bottom());
      tip->dismiss();
      QTRY_VERIFY(!tip->isVisible());
    }
    wear(win, "default");
  }

  // HoverTip's own tables: a point hover's Coordinate | X | Y, a line's # | Pixel | Page, Start/End past two points.
  void hoverBuildsTheBrowsersRows() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    CanvasWidget* canvas = openLoaded(win);
    win.settings.tooltipEnabled = win.settings.tooltipShowScreen = win.settings.tooltipShowPage = true;
    win.settings.tooltipShowCoords = true;
    stencil::core::Line line;
    line.points = {{40, 40}, {120, 40}, {200, 40}};
    canvas->setLines({line});
    const double s = canvas->getScale();
    const auto hover = [&](double ix, double iy, Qt::KeyboardModifiers mods = Qt::NoModifier) {
      const QPoint p(qRound(ix * s), qRound(iy * s));
      QMouseEvent move(QEvent::MouseMove, QPointF(p), canvas->mapToGlobal(p), Qt::NoButton, Qt::NoButton, mods);
      QApplication::sendEvent(canvas, &move);
      settle([&win] { return win.overlays.tooltip->isVisible(); }, 400);
      return win.overlays.tooltip->shownTable();
    };
    const auto point = hover(120, 40);
    QCOMPARE(point.head, (QStringList{"Coordinate", "X", "Y"}));
    QCOMPARE(point.rows.size(), 3);
    QCOMPARE(point.rows[0], (QStringList{"Pixel", "120", "40"}));
    QVERIFY(point.rows[1][0].startsWith("Page (") && point.rows[2][0].startsWith("To edge ("));
    const auto span = hover(80, 40);
    QCOMPARE(span.head.value(0), QStringLiteral("Point"));
    QCOMPARE(span.rows.size(), 2);
    QCOMPARE(span.rows[0].value(0), QStringLiteral("Start"));
    QCOMPARE(span.rows[0].value(1), QStringLiteral("40, 40 px"));
    QCOMPARE(span.rows[1].value(0), QStringLiteral("End"));
    QCOMPARE(span.hintPoints, 3);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.canvasTipTable.gui.moc"
