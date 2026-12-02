#pragma once
// The small lights a control plays (support/control/reveal/revealNeon.hpp, support/control/swap/checkNeon.cpp): a box's
// rim as two arms, a span of a polyline, a line as layered light and a flare, all on a plain QPainter.
// Browser twin: js/ui/motion/genie/neonRim.js rimArms + neonLight.js strokeLayers, flare.
#include "neonPaint.hpp"   // neonRim, rimLengths, rimSpan, NEON_THIN, light::*

#include <QPainter>
#include <QRadialGradient>
#include <algorithm>
#include <array>
#include <initializer_list>
#include <utility>

namespace stencil::support::genie {

  // A box's rim as the two arms a control's light traces, out of the middle of its left edge: one over the top, one
  // underneath, meeting on the right (browser neonRim.js rimArms).
  inline std::array<QVector<QPointF>, 2> rimArms(const QRectF& box, double radius) {
    const QVector<QPointF> rim = neonRim(box, Side::LEFT, radius);
    const qsizetype half = (rim.size() + 1) / 2;
    QVector<QPointF> under = rim.mid(half);
    std::reverse(under.begin(), under.end());
    return {rim.mid(0, half + 1), under};
  }

  // `pts` from its start to `k` (0–1) of its length.
  inline QVector<QPointF> spanTo(const QVector<QPointF>& pts, double k) {
    const QVector<double> lens = rimLengths(pts);
    return rimSpan(pts, lens, 0, lens.back() * light::clamp01(k));
  }

  // `pts` as light on a plain painter: each [width, alpha] layer in `c`, then a white core `core` wide, every width
  // times `width` and NEON_THIN (browser neonLight.js strokeLayers).
  inline void glowLine(QPainter& p, const QVector<QPointF>& pts, const QColor& c, double alpha,
                       std::initializer_list<std::pair<double, double>> layers, double core, double width = 1.0) {
    if (pts.size() < 2 || alpha <= 0) return;
    for (const auto& [w, a] : layers) {
      p.setPen(QPen(light::withAlpha(c, a * alpha), w * width * NEON_THIN, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      p.drawPolyline(pts.constData(), int(pts.size()));
    }
    p.setPen(QPen(light::withAlpha(Qt::white, alpha), core * width * NEON_THIN, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPolyline(pts.constData(), int(pts.size()));
  }

  // A flare round `at` on a plain painter, white at its centre into `c` (browser neonLight.js flare).
  inline void flareAt(QPainter& p, const QPointF& at, const QColor& c, double size, double alpha) {
    QRadialGradient g(at, size);
    g.setColorAt(0, light::withAlpha(Qt::white, alpha));
    g.setColorAt(0.25, light::withAlpha(c, 0.8 * alpha));
    g.setColorAt(1, light::withAlpha(c, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawEllipse(at, size, size);
  }

}  // namespace stencil::support::genie
