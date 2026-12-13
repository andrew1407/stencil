// The canvas readout stays on the screen under the pointer (CanvasTooltip::showAt, browser tooltip.js
// position()): on a second, shorter screen it flips above the cursor at that screen's bottom edge.
#include "CanvasTooltip.hpp"
#include <QApplication>
#include <QCursor>
#include <QFile>
#include <QScreen>
#include <QTemporaryDir>
#include <cstdio>

#include "../../support/check.hpp"

namespace {
  constexpr const char* SCREENS = R"({"screens":[
    {"name":"tall","x":0,"y":0,"width":1366,"height":900,"logicalDpi":96,"logicalBaseDpi":96,"dpr":1},
    {"name":"short","x":1366,"y":0,"width":1024,"height":480,"logicalDpi":96,"logicalBaseDpi":96,"dpr":1}]})";
}  // namespace

int main(int argc, char** argv) {
  QTemporaryDir dir;   // the platform reads its screens when the application is built
  const QString cfg = dir.filePath(QStringLiteral("screens.json"));
  {
    QFile f(cfg);
    if (f.open(QIODevice::WriteOnly)) f.write(SCREENS);
  }
  qputenv("QT_QPA_PLATFORM", ("offscreen:configfile=" + cfg).toUtf8());
  QApplication app(argc, argv);
  check(QGuiApplication::screens().size() == 2, "the two configured screens are up");

  QWidget host;
  stencil::gui::CanvasTooltip tip(&host);
  stencil::gui::TipTable table;
  table.head = {QStringLiteral("Point"), QStringLiteral("x"), QStringLiteral("y")};
  table.rows = {{QStringLiteral("P1"), QStringLiteral("10"), QStringLiteral("20")}};
  tip.setTable(table);
  const QPoint cursor(1400, 470);
  tip.showAt(cursor);
  const QRect box = tip.tableLayout().box.translated(tip.pos());
  const QRect shortScreen(1366, 0, 1024, 480);
  check(box.bottom() < cursor.y(), "near the short screen's bottom the tip flips above the cursor");
  check(shortScreen.contains(box), "…and lies wholly on the screen under the pointer");

  // Every point of a long line (Shift): the rows the screen holds, the last one counting the rest.
  QCursor::setPos(200, 200);
  for (int i = 0; i < 20000; ++i) table.rows.append({QString::number(i + 1), QStringLiteral("10, 20 px"), QStringLiteral("1, 2 mm")});
  tip.setTable(table);
  tip.showAt(QPoint(200, 200));
  const stencil::gui::TipLayout& lay = tip.tableLayout();
  const int shown = int((lay.table.height() - 1) / (lay.rowH + 1)) - 1;
  check(shown > 5 && shown < 100, qPrintable(QStringLiteral("a long table keeps the rows that fit (%1)").arg(shown)));
  check(QRect(0, 0, 1366, 900).contains(lay.box.translated(tip.pos())), "…its box wholly on the screen under the pointer");
  table.rows.resize(3);
  tip.setTable(table);
  check(tip.tableLayout().table.height() == 4 * (lay.rowH + 1) + 1, "a short table keeps every row");

  std::printf("%s (%d failure(s))\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
