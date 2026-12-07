// The breathing mark (support/logo/breathingMark.cpp, browser css/destiny/ground.css ds-orb-breathe and
// css/creed/ground.css cr-sync-breathe): its resting drop-shadow falls below it, the hover grows it, and the glow
// swells from the narrow faint end of the breath to the wide bright one.
#include "breathingMark.hpp"

#include <QApplication>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <cstdio>

#include "../../support/check.hpp"

using namespace stencil::support;

namespace {
  constexpr int SIDE = 120, MARK = 32;
  const MarkBreath LOOK{QColor(0, 0, 0, 204), 3, 2, QColor(255, 80, 40, 140), QColor(255, 80, 40), 4, 12, 1.08};

  QImage frame(double rise, double breath) {
    QPixmap mark(MARK, MARK);
    mark.fill(Qt::white);
    QImage out(SIDE, SIDE, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    paintBreathingMark(p, mark, QPointF(SIDE / 2.0, SIDE / 2.0), QSizeF(MARK, MARK), rise, breath, LOOK);
    p.end();
    return out;
  }
  int alphaAt(const QImage& img, int x, int y) { return qAlpha(img.pixel(x, y)); }
  // The rows past the mark's edge (rest: 16 px from its centre) that carry any light.
  int reach(const QImage& img) {
    int far = 0;
    for (int d = MARK / 2; d < SIDE / 2; ++d)
      if (alphaAt(img, SIDE / 2, SIDE / 2 - d - 1) > 4) far = d - MARK / 2 + 1;
    return far;
  }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  const QImage rest = frame(0, 0), faint = frame(1, 0), full = frame(1, 1);
  check(alphaAt(rest, SIDE / 2, SIDE / 2 + MARK / 2 + 1) > alphaAt(rest, SIDE / 2, SIDE / 2 - MARK / 2 - 2),
        "at rest the drop-shadow falls below the mark, not above it");
  check(qRed(faint.pixel(SIDE / 2, SIDE / 2 - MARK / 2 - 2)) > qBlue(faint.pixel(SIDE / 2, SIDE / 2 - MARK / 2 - 2)),
        "hovered, the ring round the mark is the glow's colour, not the black drop");
  check(alphaAt(faint, SIDE / 2, SIDE / 2 - MARK / 2 - 1) == 255, "hovered, the mark grows past its resting edge");
  check(reach(full) > reach(faint) + 4, "the full breath's glow reaches well past the faint one");
  check(alphaAt(full, SIDE / 2, SIDE / 2 - MARK / 2 - 6) > alphaAt(faint, SIDE / 2, SIDE / 2 - MARK / 2 - 6),
        "the full breath is brighter beside the mark than the faint one");
  std::printf(failures ? "FAILED: %d\n" : "all passed (%d failures)\n", failures);
  return failures ? 1 : 0;
}
