#pragma once
// The stroke's looks beside the plain spark and wake (strokeGrowth.hpp): Particles draws the line from its start to the
// point under a tail of motes along all of it; Neon shoots it as a laser, straight and fast, under a head that
// throws sparks, and lands in a flash. Browser port: js/core/line/strokeLooks.js. Painted in IMAGE px, scaled.
#include "strokeGrowth.hpp"

#include <QColor>
#include <QPainter>
#include <QPolygonF>

namespace stencil::gui::stroke {

  // The flight's length as a share of the plain one.
  double lookPace(support::DrawingStyle look);
  // Where the vertex sits `fly` through its flight: Particles eases out like a pen, Neon goes straight at one speed.
  QPointF lookPoint(const Flight& f, double fly);
  // Particles keeps the vertex's mark off until it lands.
  bool hidesVertex(const Flight& f, const Phase& ph);

  // What the look paints of the vertex at `i` of `poly` (the drawn points): under the line, Neon's tube; over it, the
  // particle tail or the laser head, then the landing.
  struct LookFrame {
    const QPolygonF& poly;
    int i;
    QColor color;
    double thickness;
    double r;   // the point radius
  };
  void paintLookUnder(QPainter& p, const Flight& f, const Phase& ph, const LookFrame& k);
  void paintLookOver(QPainter& p, const Flight& f, const Phase& ph, const LookFrame& k);

}  // namespace stencil::gui::stroke
