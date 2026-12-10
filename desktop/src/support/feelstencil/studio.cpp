#include "studio.hpp"

#include "../playstencil/sky.hpp"
#include "../cssShadow/box.hpp"
#include "../uiTimings.hpp"

#include <QLinearGradient>

#include <cmath>

namespace stencil::support {

  namespace {
    void studio(QPainter& p, const QRect& area, const QRect& clip, bool dark) {
      QLinearGradient g(area.topLeft(), area.bottomLeft());
      const double w = area.width(), h = area.height();
      const QPointF o = area.topLeft();
      if (!dark) {
        const std::pair<double, const char*> STOPS[] = {{0, "#474747"}, {0.24, "#626262"}, {0.54, "#bdbdbd"}, {0.62, "#d4d4d4"}, {0.82, "#a9a9a9"}, {1, "#8c8c8c"}};
        for (const auto& [at, hex] : STOPS) g.setColorAt(at, QColor(hex));
        p.fillRect(clip, g);
        return;
      }
      const std::pair<double, const char*> STOPS[] = {{0, "#050505"}, {0.24, "#1b1b1b"}, {0.52, "#3a3a3a"}, {0.72, "#2c2c2c"}, {1, "#0c0c0c"}};
      for (const auto& [at, hex] : STOPS) g.setColorAt(at, QColor(hex));
      p.fillRect(clip, g);
      cssEllipse(p, clip, o + QPointF(w / 2, h * 0.78), w * 0.9, h * 0.16, QColor(150, 150, 150, 89), 0, QColor(150, 150, 150, 0), 0.7);
      // ellipse 70% 38% at 50% 54%: #6a6a6a, #3e3e3e 45%, transparent 78%.
      QRadialGradient glow(QPointF(0, 0), 1);
      glow.setColorAt(0, QColor("#6a6a6a")), glow.setColorAt(0.45, QColor("#3e3e3e")), glow.setColorAt(0.78, QColor(62, 62, 62, 0));
      glow.setColorAt(1, QColor(62, 62, 62, 0));
      QBrush brush(glow);
      brush.setTransform(QTransform::fromScale(w * 0.7, h * 0.38) * QTransform::fromTranslate(o.x() + w / 2, o.y() + h * 0.54));
      p.fillRect(clip, brush);
    }

    void floorLight(QPainter& p, const QRect& area, const QRect& clip, bool dark, qint64 ms) {
      const double k = flBreath(ms), w = area.width(), h = area.height();
      const QPointF o = area.topLeft(), mid = o + QPointF(w / 2, h / 2);
      p.save();
      p.setOpacity(0.75 + 0.25 * k);
      p.translate(mid);
      p.scale(1 + 0.06 * k, 1 + 0.06 * k);
      p.translate(-mid);
      const QRect inner = p.transform().inverted().mapRect(clip);
      if (!dark) {
        cssEllipse(p, inner, o + QPointF(w / 2, h * 0.64), w * 0.6, h * 0.22, QColor(255, 255, 255, 107), 0, QColor(255, 255, 255, 0), 0.7);
      } else {
        cssEllipse(p, inner, o + QPointF(w / 2, h * 0.56), w * 0.6, h * 0.26, QColor(255, 255, 255, 41), 0, QColor(255, 255, 255, 0), 0.7);
        cssEllipse(p, inner, mid, w / 2 * std::sqrt(2.0), h / 2 * std::sqrt(2.0), QColor(0, 0, 0, 0), 0.6, QColor(0, 0, 0, 115), 1);
      }
      p.restore();
    }

    // ground.css fl-sweep: a 300%-wide 104deg band slid two windows to the right, its centre from -.5w to 1.5w.
    void sweep(QPainter& p, const QRect& area, const QRect& clip, bool dark, qint64 ms) {
      const double u = double(ms % FL_SWEEP_MS) / FL_SWEEP_MS, w = area.width();
      const QRectF band(area.left() - 2 * w * (1 - u), area.top(), 3 * w, area.height());
      QLinearGradient g = cssLinear(band, 104);
      const QColor clear(255, 255, 255, 0), lit(255, 255, 255, dark ? 11 : 23);
      g.setColorAt(0, clear), g.setColorAt(0.38, clear), g.setColorAt(0.5, lit), g.setColorAt(0.62, clear), g.setColorAt(1, clear);
      p.fillRect(clip, g);
    }
  }  // namespace

  // ground.css fl-breathe: 0% → 50% → 100%, each half on ease-in-out, cubic-bezier(.42, 0, .58, 1), solved for time.
  double flBreath(qint64 ms) {
    static const QEasingCurve EASE = cubicBezier(0.42, 0, 0.58, 1);
    const double u = double(ms % FL_BREATHE_MS) / FL_BREATHE_MS;
    return u < 0.5 ? EASE.valueForProgress(u * 2) : 1 - EASE.valueForProgress(u * 2 - 1);
  }

  void paintFeelStencilSky(QPainter& p, const QRect& area, const QRect& clip, const FlTokens& t, qint64 ms) {
    p.save();
    studio(p, area, clip, t.dark);
    floorLight(p, area, clip, t.dark, ms);
    sweep(p, area, clip, t.dark, ms);
    p.restore();
  }

  void paintFeelStencilSheet(QPainter& p, const QRect& box, const FlTokens& t) {
    if (box.width() < 3 || box.height() < 3) return;
    // --fl-shadow: 0 10px 26px rgba(0,0,0,.24); the dark face 0 10px 28px rgba(0,0,0,.6).
    paintCssShadow(p, box, {QPointF(0, 10), t.dark ? 28.0 : 26.0, 0, t.dark ? QColor(0, 0, 0, 153) : QColor(0, 0, 0, 61)});
    p.save();
    p.fillRect(box, t.sheet);
    p.setPen(QPen(t.rule, 1));
    p.setBrush(Qt::NoBrush);
    p.drawRect(QRectF(box).adjusted(0.5, 0.5, -0.5, -0.5));
    p.restore();
  }

}  // namespace stencil::support
