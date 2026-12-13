// The drawing styles (src/canvas/draw/strokeLooks.hpp), a section of the stroke-growth suite: Particles draws the
// line from its start with a tail of motes behind the tip, Neon shoots it straight at one speed in under half the time,
// Transition keeps the eased bow, and each flight keeps the style in force as it left. Browser strokeLooks.test.js.
#include "strokeLooks.hpp"

#include <QImage>
#include <QPainter>
#include <QTransform>
#include <algorithm>
#include <cstdio>

#include "../../support/check.hpp"

namespace fx = stencil::gui::stroke;
namespace core = stencil::core;
using stencil::support::DrawingStyle;

namespace {
  // Lit pixels a look paints over a flight at `fly` (ripple 0 in flight, `ripple` once landed).
  int litAt(const fx::Flight& f, double fly, double ripple, const QTransform& view = {}) {
    QImage img(QSize(120, 80) * std::max(1.0, view.m11()), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);   // as the canvas paints
    p.setTransform(view);
    fx::Phase ph;
    ph.fly = fly;
    ph.ripple = ripple;
    const QPolygonF poly{f.from, fx::lookPoint(f, fly)};
    fx::paintLookOver(p, f, ph, {poly, 1, QColor(255, 0, 170), 3.0, 4.0});
    p.end();
    int lit = 0;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x) lit += qAlpha(img.pixel(x, y)) > 0;
    return lit;
  }
}  // namespace

void strokeLooks() {
  std::printf("drawing styles:\n");
  core::Line line;
  line.points = {core::Point{10, 40}, core::Point{100, 40}};
  for (const auto& [style, pace] : {std::pair{DrawingStyle::PARTICLES, 1.2}, {DrawingStyle::NEON, 0.4}, {DrawingStyle::TRANSITION, 1.0}}) {
    stencil::support::setDrawingStyle(style);
    fx::Fx flights;
    flights.flyIn(-1, line, 1, 0.0);
    const fx::Flight* f = flights.at(-1, line.points[1]);
    check(f && f->look == style, "a flight keeps the style in force as it left");
    check(f && std::fabs(f->fly - fx::flyMs(90.0) * pace) < 1e-9, "…and flies its share of the plain flight");
  }
  stencil::support::setDrawingStyle(DrawingStyle::PARTICLES);

  fx::Flight f;
  f.from = QPointF(10, 40);
  f.to = QPointF(100, 40);
  f.look = DrawingStyle::PARTICLES;
  fx::Phase flying;
  flying.fly = 0.6;
  const QPointF half = fx::lookPoint(f, 0.5);
  check(half.y() == 40 && half.x() > 55 && half.x() < 100 && fx::lookPoint(f, 1.0) == f.to,
        "particles: the line draws from its start, past half way at half time");
  check(fx::hidesVertex(f, flying), "…no mark on the vertex until it lands");
  check(litAt(f, 0.6, 0.0) > 0, "…the tip and its tail of motes");
  check(litAt(f, 1.0, 1.0) == 0, "…the tail drifted out once landed");
  const int plain = litAt(f, 0.6, 0.0), zoomed = litAt(f, 0.6, 0.0, QTransform::fromScale(2, 2));
  check(zoomed > 3 * plain && zoomed < 5 * plain, "…its motes (sprites, blitted in device space) grow with the view");
  check(litAt(f, 0.6, 0.0, QTransform().rotate(3)) > 0, "…and a turned view still draws them, as ellipses");
  f.look = DrawingStyle::NEON;
  check(fx::lookPoint(f, 0.5) == QPointF(55, 40) && !fx::hidesVertex(f, flying), "neon: straight at the point, at one speed");
  check(litAt(f, 0.5, 0.0) > 0 && litAt(f, 1.0, 1.0) == 0, "…a laser head in flight, gone once the flash has faded");
}
