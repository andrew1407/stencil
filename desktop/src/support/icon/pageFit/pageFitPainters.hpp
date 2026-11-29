#pragma once
// The page-fit and anchor glyphs as QPainter strokes in the 16-unit box, the pen set, each `t`
// 0..1 through its hover (1 = rest). Private to pageFitIcons.cpp; the browser twin is
// browser/js/ui/pageFit/icons.js with its keyframes in browser/css/animations/pageFit.css.
#include "pageFitCore.hpp"
#include "../motionIcons.hpp"   // mmOut / mmEaseOut

#include <QPainter>
#include <QPolygonF>
#include <cmath>

namespace stencil::support::pfpaint {

  inline const QRectF PORTRAIT(4, 1.5, 8, 13), LANDSCAPE(1.5, 4, 13, 8);

  // CSS ease-in-out, cubic-bezier(0.42, 0, 0.58, 1), sampled by bisection like mmOut.
  inline double easeInOut(double t) {
    double lo = 0, hi = 1, u = t;
    for (int i = 0; i < 20; i++) {
      u = 0.5 * (lo + hi);
      const double x = 3 * (1 - u) * (1 - u) * u * 0.42 + 3 * (1 - u) * u * u * 0.58 + u * u * u;
      if (x < t) lo = u; else hi = u;
    }
    return 3 * (1 - u) * u * u + u * u * u;
  }

  // A dash in units; Qt counts one in pen widths (1.6).
  inline void dashed(QPainter& p, double on, double off) {
    QPen pen = p.pen();
    pen.setDashPattern({on / 1.6, off / 1.6});
    p.setPen(pen);
  }

  // The first `len` units of a polyline.
  inline QPolygonF along(const QPolygonF& pts, double len) {
    QPolygonF run{pts.first()};
    QPointF from = pts.first();
    for (const QPointF& to : pts) {
      if (len <= 0) break;
      const QPointF d = to - from;
      const double seg = std::hypot(d.x(), d.y());
      if (seg > 0) {
        run << (len >= seg ? to : from + d * (len / seg));
        len -= seg;
      }
      from = to;
    }
    return run;
  }

  // pfShake: -1.2 / +1.2 units at each sixth, eased per step, still at both ends.
  inline double shake(double t) {
    if (t <= 0 || t >= 1) return 0;
    static constexpr double AT[] = {0, -1.2, 1.2, -1.2, 1.2, -1.2, 0};
    const int i = std::min(5, static_cast<int>(t * 6));
    return AT[i] + (AT[i + 1] - AT[i]) * easeInOut(t * 6 - i);
  }

  // pfDash: an L on each corner and a dash centred on each side (3 on, 2 off from 1.5 before the
  // top-left), drawn clockwise from there while hovering.
  inline void paintCrop(QPainter& p, double t) {
    dashed(p, 3, 2);
    QPen pen = p.pen();
    pen.setCapStyle(Qt::FlatCap);
    p.setPen(pen);
    static const QPolygonF RUN{{3, 4.5}, {3, 3}, {13, 3}, {13, 13}, {3, 13}, {3, 4.5}};
    p.drawPolyline(t <= 0 || t >= 1 ? RUN : along(RUN, 40 * t));
  }

  // pfShaft over the first 0.35 s of 0.45, pfHead fading in over the last 35%.
  inline void paintFit(QPainter& p, const QRectF& page, double t) {
    p.drawRect(page);
    const double ks = t >= 1 ? 1 : mmEaseOut(std::clamp(t / (0.35 / 0.45), 0.0, 1.0));
    const QPointF c(8, 8);
    for (const QPointF& end : {QPointF(5.5, 10.5), QPointF(10.5, 5.5)})
      if (ks > 0.01) p.drawLine(c, c + (end - c) * ks);
    const double kh = std::clamp((t - 0.65) / 0.35, 0.0, 1.0);
    if (kh <= 0.01) return;
    p.setOpacity(t >= 1 ? 1 : mmEaseOut(kh));
    p.drawPolyline(QPolygonF{{5.5, 8.3}, {5.5, 10.5}, {7.7, 10.5}});
    p.drawPolyline(QPolygonF{{8.3, 5.5}, {10.5, 5.5}, {10.5, 7.7}});
  }

  inline void paintPlace(QPainter& p, const QRectF& page, double t) {
    p.drawRect(page);
    p.drawRect(QRectF(5.5 + shake(t), 5.5, 5, 5));
  }

  // The 5-unit square 1.5 in from the 12-unit frame at its share of the 4 units left over;
  // the centre shakes eased out (pfSettle: a swing at each t = 1 − √(1 − k/6)), the rest travel in (pfAnchor).
  inline void paintAnchor(QPainter& p, const QString& key, double t) {
    p.drawRect(QRectF(2, 2, 12, 12));
    const auto share = model::pageAnchorShare(key);
    const QPointF rest(3.5 + 4 * share.first, 3.5 + 4 * share.second), mid(5.5, 5.5);
    const QPointF at = model::pageAnchorOf(key) == core::PageAnchor::CENTER
        ? mid + QPointF(t >= 1 ? 0 : shake(1 - (1 - t) * (1 - t)), 0)
        : mid + (rest - mid) * (t >= 1 ? 1 : mmOut(t));
    p.drawRect(QRectF(at, QSizeF(5, 5)));
  }

}  // namespace stencil::support::pfpaint
