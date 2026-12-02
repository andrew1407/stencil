// Neon's check and uncheck (src/support/control/swap/checkNeon.hpp) and its show (control/reveal/revealNeon.hpp, the idle
// card's Neon arrival): the rim is traced in as light and at either end nothing of the light is left over the real box.
#include "controlSwapParts.hpp"
#include "checkNeon.hpp"
#include "../../../../src/support/control/reveal/revealNeon.hpp"

#include <QImage>
#include <QPainter>

namespace {
  // Lit pixels a frame at `t` paints over a 16 px box with 12 px of room.
  int litAt(bool on, double t, bool reveal = false) {
    QImage img(reveal ? 140 : 40, 40, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    if (reveal) stencil::gui::paintRevealNeon(p, QRectF(12, 12, 116, 16), on, t, QColor(0x7c, 0x3a, 0xed), 6);
    else stencil::gui::paintCheckNeon(p, QRectF(12, 12, 16, 16), on, t, QColor(0x7c, 0x3a, 0xed));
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
  check(litAt(true, 0.2, true) > 0 && litAt(true, 0.5, true) > litAt(true, 0.2, true), "a show: the rim traced in further");
  check(litAt(true, 1.0, true) == 0 && litAt(false, 1.0, true) == 0, "…and nothing of it left at either end");
}
