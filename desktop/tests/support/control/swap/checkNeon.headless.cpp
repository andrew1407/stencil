// Neon's check and uncheck (src/support/control/swap/checkNeon.hpp): a tick traces the box's rim and shoots its tick in
// as light; an untick burns out; at either end nothing of the light is left over the real box.
#include "controlSwapParts.hpp"
#include "checkNeon.hpp"

#include <QImage>
#include <QPainter>

namespace {
  // Lit pixels a frame at `t` paints over a 16 px box with 12 px of room.
  int litAt(bool on, double t) {
    QImage img(40, 40, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    stencil::gui::paintCheckNeon(p, QRectF(12, 12, 16, 16), on, t, QColor(0x7c, 0x3a, 0xed));
    p.end();
    int lit = 0;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x) lit += qAlpha(img.pixel(x, y)) > 0;
    return lit;
  }
}  // namespace

void checkNeonFrames() {
  std::printf("neon check:\n");
  check(litAt(true, 0.2) > 0 && litAt(true, 0.6) > litAt(true, 0.2), "a tick: the rim traced, then the tick shot in");
  check(litAt(true, 1.0) == 0, "…nothing left over the real tick");
  check(litAt(false, 0.05) > 0 && litAt(false, 1.0) == 0, "an untick: the lit box burns out");
}
