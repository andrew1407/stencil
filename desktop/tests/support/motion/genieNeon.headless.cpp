// Headless check of Neon's frame (src/support/genie/neonPaint.hpp): the rim starts mid-way along the edge facing
// the opener, nothing shows in the opener, only the picture is left at rest, and beams light the space between.
#include "../../../src/support/genie/neonFrame.hpp"
#include "../../../src/support/genie/neonPaint.hpp"

#include <QGuiApplication>
#include <QImage>
#include <QPainter>

using namespace stencil::support::genie;

#include "../../support/check.hpp"

namespace {
  // Painted alpha summed over `box` of a frame at progress `p`.
  struct Frame { QImage img; };
  Frame paintAt(double p, const QPixmap& shot, const QRectF& win, const QRectF& icon) {
    QImage img(600, 600, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter painter(&img);
    light::Buffers buffers;
    paintNeon(painter, shot, win, icon, Side::DOWN, p, neonLook(QColor(0x7c, 0x3a, 0xed)), buffers);
    painter.end();
    return {img};
  }
  long lit(const QImage& img, const QRect& box) {
    long sum = 0;
    for (int y = box.top(); y <= box.bottom(); ++y)
      for (int x = box.left(); x <= box.right(); ++x) sum += qAlpha(img.pixel(x, y));
    return sum;
  }
}  // namespace

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);
  const QRectF win(100, 100, 300, 200), icon(240, 520, 20, 4);
  const QVector<QPointF> rim = neonRim(win, Side::DOWN);
  check(rim.front() == QPointF(250, 300) && rim.back() == rim.front(), "the rim starts mid-bottom, facing the opener, and closes");
  check(neonRim(win, Side::LEFT).front() == QPointF(100, 200), "…mid-left for an opener on the left");

  QPixmap shot(300, 200);
  shot.fill(Qt::white);
  const QRect between(200, 340, 100, 150);   // the space the beams cross
  check(lit(paintAt(1.0, shot, win, icon).img, QRect(0, 0, 600, 600)) == 0, "in the opener nothing shows");
  check(lit(paintAt(0.7, shot, win, icon).img, between) > 0, "mid-flight the beams cross the gap");
  const QImage rest = paintAt(0.0, shot, win, icon).img;
  check(lit(rest, between) == 0, "at rest every beam is gone");
  check(qAlpha(rest.pixel(250, 200)) == 255 && qAlpha(rest.pixel(90, 90)) == 0, "only the picture is left, whole");
  const NeonLook look = neonLook(QColor(0x7c, 0x3a, 0xed));
  check(look.colors[0] == QColor(0x7c, 0x3a, 0xed) && look.colors[1] != look.colors[0], "the accent and its hue neighbours");
  const NeonLook black = neonLook(Qt::black, 10.0, true), white = neonLook(Qt::white, 10.0, false);
  check(black.colors[0].lightness() > 140 && white.colors[0].lightness() < 160, "a tube reads over its face (browser neonColors)");
  check(black.colors[1] != black.colors[3] && black.colors[1] != black.colors[0], "a hueless accent gets two tinted neighbours");
  // Two flights of different sizes each keep their own buffers: neither reallocates the other's (neonFrame.hpp).
  QImage canvas(600, 600, QImage::Format_ARGB32_Premultiplied);
  canvas.fill(Qt::transparent);
  QPainter painter(&canvas);
  light::Buffers small, large;
  const NeonLook l = neonLook(QColor(0x7c, 0x3a, 0xed));
  paintNeon(painter, shot, QRectF(50, 50, 80, 60), icon, Side::DOWN, 0.5, l, small);
  paintNeon(painter, shot, win, icon, Side::DOWN, 0.5, l, large);
  const QSize smallSize = small.layers[0].image.size();
  const uchar* largeBits = large.layers[0].image.constBits();
  paintNeon(painter, shot, QRectF(50, 50, 80, 60), icon, Side::DOWN, 0.4, l, small);
  paintNeon(painter, shot, win, icon, Side::DOWN, 0.4, l, large);
  painter.end();
  check(small.layers[0].image.size() == smallSize && large.layers[0].image.constBits() == largeBits,
        "each flight's light keeps its own buffers between frames");
  check(small.layers[0].image.size() != large.layers[0].image.size(), "…sized to its own flight");
  return failures ? 1 : 0;
}
