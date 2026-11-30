#pragma once
// How Neon's light is drawn (neonPaint.cpp): the thin bright lines into a buffer at the logical size, the wide faint
// glow into one at half of it, both laid over the window once a frame (neonFrame.hpp). Each call draws into one
// horizontal band of the buffers and skips what misses it, so the bands paint in parallel. Header-only; a band's
// calls are safe off the GUI thread once warmFlares has run. Browser twin: genie/neon.js (canvas).
#include <QHash>
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QVector>
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace stencil::support::genie {
  // Every line's width is scaled by this, as neon.js NEON_THIN: the tubes and beams read finer (user report).
  inline constexpr double NEON_THIN = 1 / 1.3;
}  // namespace stencil::support::genie

namespace stencil::support::genie::light {

  // The line width (px) from which a stroke is glow.
  inline constexpr double GLOW_MIN_PX = 3.0;
  // Antialiasing's reach past a shape, in logical px at the coarsest buffer: a band's cull keeps it.
  inline constexpr double CULL_PAD_PX = 4.0;

  using Polyline = QVector<QPointF>;
  inline const QColor WHITE(255, 255, 255);
  inline double clamp01(double v) { return std::clamp(v, 0.0, 1.0); }
  inline QColor withAlpha(QColor c, double a) { c.setAlphaF(float(clamp01(a))); return c; }
  // Smoothstep over 0..1, clamped (neonLight.js smooth).
  inline double ease(double v) { const double x = clamp01(v); return x * x * (3 - 2 * x); }
  // A stable 0–1 noise per integer pair (neonLight.js hash): the flicker and zigzag change by step, not frame rate.
  inline double hash(double a, double b = 0) { const double s = std::sin(a * 127.1 + b * 311.7) * 43758.5453; return s - std::floor(s); }

  // One band of the two buffers: its painters, the logical rows each covers, and whether anything landed in it.
  struct Light {
    QPainter& core;
    QPainter& glow;
    QRectF coreBand, glowBand;
    bool coreLit = false, glowLit = false;
    // True, and the band marked lit, when `box` (logical) reaches the band of the buffer it is drawn into.
    bool reaches(const QRectF& box, bool isGlow) {
      if (!(isGlow ? glowBand : coreBand).intersects(box)) return false;
      (isGlow ? glowLit : coreLit) = true;
      return true;
    }
    // Whether `box` reaches either band, marking nothing.
    bool touches(const QRectF& box) const { return coreBand.intersects(box) || glowBand.intersects(box); }
  };

  inline QRectF boundsOf(const Polyline& pts, double pad) {
    if (pts.isEmpty()) return {};
    double l = pts[0].x(), r = l, t = pts[0].y(), b = t;
    for (const QPointF& q : pts) { l = std::min(l, q.x()); r = std::max(r, q.x()); t = std::min(t, q.y()); b = std::max(b, q.y()); }
    return QRectF(l - pad, t - pad, r - l + 2 * pad, b - t + 2 * pad);
  }

  inline void stroke(Light& light, const Polyline& pts, const QBrush& brush, double width) {
    double w = width * NEON_THIN;
    const bool isGlow = w >= GLOW_MIN_PX;
    QPainter& p = isGlow ? light.glow : light.core;
    // A core is a whole buffer pixel at least: thinner, antialiasing smeared it faint beside the browser's, which
    // draws at device resolution.
    if (!isGlow) w = std::max(w, 1.0 / p.transform().m11());
    if (!light.reaches(boundsOf(pts, w / 2 + CULL_PAD_PX), isGlow)) return;
    p.setPen(QPen(brush, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPolyline(pts.constData(), int(pts.size()));
  }
  // A line drawn as light: wide and faint, then narrower and brighter, a white core last.
  inline void glowStroke(Light& light, const Polyline& pts, const QColor& c, double alpha, double w) {
    for (const auto& [k, a] : {std::pair{7.0, 0.1}, {3.0, 0.3}, {1.0, 0.9}}) stroke(light, pts, withAlpha(c, a * alpha), w * k);
    stroke(light, pts, withAlpha(WHITE, alpha), w * 0.45);
  }
  // The faint coat of the accent over what the frame has framed, `lit` of the way traced: straight onto the window,
  // under the light, since it covers the whole window and would light every band.
  inline void tubeCoat(QPainter& window, const Polyline& rim, const QColor& c, double alpha, double lit) {
    QPainterPath inside;
    inside.addPolygon(QPolygonF(rim));
    window.fillPath(inside, withAlpha(c, 0.07 * alpha * lit));
  }
  // The frame as a neon tube: a halo inside it, a wide bloom, brighter toward the line, a white-hot core (browser
  // neon.js tubeStroke).
  inline void tubeStroke(Light& light, std::initializer_list<const Polyline*> trace, const Polyline& rim, const QColor& c,
                         double alpha) {
    bool halo = false;
    for (const Polyline* part : trace) halo = light.reaches(boundsOf(*part, 15 * NEON_THIN + CULL_PAD_PX), true) || halo;
    if (halo) {
      QPainterPath inside;
      inside.addPolygon(QPolygonF(rim));
      light.glow.save();
      light.glow.setClipPath(inside, Qt::IntersectClip);
      for (const auto& [w, a] : {std::pair{30.0, 0.1}, {14.0, 0.2}, {6.0, 0.3}})
        for (const Polyline* part : trace) {
          light.glow.setPen(QPen(withAlpha(c, a * alpha), w * NEON_THIN, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
          light.glow.drawPolyline(part->constData(), int(part->size()));
        }
      light.glow.restore();
    }
    for (const auto& [w, a] : {std::pair{22.0, 0.08}, {11.0, 0.17}, {5.0, 0.38}, {2.6, 0.9}})
      for (const Polyline* part : trace) stroke(light, *part, withAlpha(c, a * alpha), w);
    for (const Polyline* part : trace) stroke(light, *part, withAlpha(WHITE, 0.95 * alpha), 1.3);
  }
  // A beam from `s` to `h`, transparent at its tail; `layers` are (width, alpha) pairs. Culled before its gradient is
  // built: most of a frame's beams miss most bands.
  inline void beam(Light& light, const QPointF& s, const QPointF& h, const QColor& c, double tailA, double headA,
                   std::initializer_list<std::pair<double, double>> layers) {
    double widest = 0;
    for (const auto& [w, a] : layers) widest = std::max(widest, w);
    const Polyline line{s, h};
    if (!light.touches(boundsOf(line, widest * NEON_THIN / 2 + CULL_PAD_PX))) return;
    QLinearGradient g(s, h);
    for (const auto& [w, a] : layers) {
      g.setColorAt(0, withAlpha(c, tailA * a));
      g.setColorAt(1, withAlpha(c, headA * a));
      stroke(light, line, g, w);
    }
  }

  // A flare stamped from a sprite drawn once per colour; a radial gradient per flare (a hundred a frame) cost more
  // than the rest of the frame. Bounded: a handful of colours per accent, made on the GUI thread (warmFlares).
  inline QHash<QRgb, QImage>& flareSprites() { static QHash<QRgb, QImage> sprites; return sprites; }
  inline void warmFlares(std::initializer_list<QColor> colors) {
    QHash<QRgb, QImage>& sprites = flareSprites();
    if (sprites.size() > 32) sprites.clear();
    for (const QColor& c : colors) {
      if (sprites.contains(c.rgb())) continue;
      constexpr int PX = 64;
      QImage sprite(PX, PX, QImage::Format_ARGB32_Premultiplied);
      sprite.fill(Qt::transparent);
      QPainter sp(&sprite);
      sp.setRenderHint(QPainter::Antialiasing, true);
      QRadialGradient g(PX / 2.0, PX / 2.0, PX / 2.0);
      g.setColorAt(0, WHITE);
      g.setColorAt(0.25, withAlpha(c, 0.8));
      g.setColorAt(1, withAlpha(c, 0));
      sp.setPen(Qt::NoPen);
      sp.setBrush(g);
      sp.drawEllipse(QRectF(0, 0, PX, PX));
      sp.end();
      sprites.insert(c.rgb(), sprite);
    }
  }
  inline void flare(Light& light, const QPointF& at, const QColor& c, double size, double alpha) {
    if (alpha <= 0.01) return;
    const QRectF box(at.x() - size, at.y() - size, 2 * size, 2 * size);
    const auto it = std::as_const(flareSprites()).constFind(c.rgb());
    if (it == flareSprites().constEnd() || !light.reaches(box.adjusted(-1, -1, 1, 1), false)) return;
    light.core.setOpacity(clamp01(alpha));
    light.core.drawImage(box, *it, QRectF(it->rect()));
    light.core.setOpacity(1.0);
  }

}  // namespace stencil::support::genie::light
