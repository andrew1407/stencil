// The sheets' whole-border pass (src/support/sheets/solidBorders): a translucent border on more than one side is
// flattened onto its rule's background (a state rule's base selector's, else the surface), in every colour spelling
// the sheets use; a one-sided, opaque, transparent or gradient border, and anything inside a comment, stay as written.
// Two passes change nothing more than one, so a sheet re-read and re-set is stable. Finally the pass runs on a real Qt
// widget, drawn: the ring's straight sides come out one colour where the translucent one broke at its corners.
#include "solidBorders.hpp"

#include <QApplication>
#include <QFrame>
#include <QImage>
#include <QSet>
#include <cstdio>

#include "../../support/check.hpp"

namespace sup = stencil::support;

namespace {
  const QColor BLACK(0, 0, 0);
  bool has(const QString& sheet, const char* text) { return sheet.contains(QLatin1String(text)); }

  // How many colours the top row and the left column of a drawn frame's ring take, past its corners.
  int sideColours(const QString& sheet) {
    QFrame f;
    f.setStyleSheet(sheet);
    f.resize(80, 40);
    f.show();
    QApplication::processEvents();
    const QImage im = f.grab().toImage();
    const int in = int(5 * im.devicePixelRatio());   // from where the 5px corners meet the sides
    QSet<QRgb> top, side;
    for (int x = in; x < im.width() - in; ++x) top.insert(im.pixel(x, 0));
    for (int y = in; y < im.height() - in; ++y) side.insert(im.pixel(0, y));
    return int(top.size() + side.size());
  }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);

  const QString flat = sup::solidBorders(QStringLiteral("A{background:#000000;border:1px solid rgba(255,0,0,0.5);}"), BLACK);
  check(has(flat, "border:1px solid #800000;"), "a half-red border on black flattens to its mix");
  check(has(sup::solidBorders(QStringLiteral("A{background:#ffffff;border:2px solid rgba(0,0,0,64);}"), BLACK), "#bfbfbf"),
        "an alpha of 0..255 reads as Qt reads it");
  // Qt holds 50% as 128/255, so half black over white is #7f7f7f, as Qt paints it.
  check(has(sup::solidBorders(QStringLiteral("A{background:#ffffff;border-color:rgba(0,0,0,50%) #00ff00;}"), BLACK), "#7f7f7f #00ff00"),
        "a percentage, and only the translucent one of border-color's values");
  check(has(sup::solidBorders(QStringLiteral("A{border:1px solid #80ff0000;}"), QColor(Qt::white)), "#ff7f7f"),
        "a #AARRGGBB border over no background lays on the surface");

  const QString states = sup::solidBorders(
      QStringLiteral("QPushButton{background:#ffffff;}QPushButton:hover{border:1px solid rgba(0,0,0,0.5);}"), BLACK);
  check(has(states, "QPushButton:hover{border:1px solid #7f7f7f;}"), "a state rule's border lies on its base selector's background");
  const QString dead = sup::solidBorders(
      QStringLiteral("QPushButton{background:#ffffff;}QPushButton:disabled{background:#000000;}QPushButton:hover{border:1px solid rgba(255,255,255,0.5);}"), BLACK);
  check(has(dead, "#ffffff;}QPushButton:disabled") && has(dead, "hover{border:1px solid #ffffff;}"),
        "another state's background never stands behind a state rule");

  const QString grad = sup::solidBorders(
      QStringLiteral("A{background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #ffffff,stop:1 #000000);border:1px solid rgba(255,0,0,0.5);}"), BLACK);
  check(has(grad, "#bf4040"), "a gradient background stands in by the mean of its stops");

  const QString kept = QStringLiteral(
      "A{border-bottom:1px solid rgba(0,0,0,0.5);}B{border:1px solid #123456;}C{border:1px solid transparent;}"
      "D{border:1px solid qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 rgba(0,0,0,0.5),stop:1 #000000);}"
      "/* E{border:1px solid rgba(0,0,0,0.5);} */");
  check(sup::solidBorders(kept, BLACK) == kept, "one-sided, opaque, transparent, gradient and commented borders stay");

  const QString sheet = QStringLiteral("QFrame{background:rgba(10,24,26,0.35);border:2px solid rgba(204,218,216,0.24);border-radius:5px;}");
  const QColor ground(19, 38, 41);
  const QString once = sup::solidBorders(sheet, ground);
  check(sup::solidBorders(once, ground) == once, "a second pass changes nothing");
  sup::setSheetGround(ground);
  check(sup::solidSheet(sheet) == once && sup::solidSheet(QStringLiteral("QLabel{color:red;}")) == QStringLiteral("QLabel{color:red;}"),
        "solidSheet flattens on the set ground and hands a borderless sheet back as it came");

  check(sideColours(sheet) > 2, "drawn as written, the translucent ring breaks at its corners (the bug this pass is for)");
  check(sideColours(once) == 2, "drawn after the pass, each straight side is one colour");

  std::printf("solidBorders: %s\n", failures ? "FAILED" : "OK");
  return failures ? 1 : 0;
}
