#include "scene.hpp"

#include "glow.hpp"
#include "geometry.hpp"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>

#include <functional>

namespace stencil::support {

  namespace {
    using Draw = std::function<void(QPainter&)>;

    QLinearGradient vertical(double y0, double y1, const RwStops& stops) {
      QLinearGradient g(0, y0, 0, y1);
      for (const auto& [color, at] : stops) g.setColorAt(at, color);
      return g;
    }

    QPainterPath polyline(const QVector<QPointF>& pts, bool close) {
      QPainterPath path;
      if (pts.isEmpty()) return path;
      path.moveTo(pts[0]);
      for (qsizetype i = 1; i < pts.size(); ++i) path.lineTo(pts[i]);
      if (close) path.closeSubpath();
      return path;
    }

    // `draw` (within `bounds`) under a canvas shadow of `blur` in `color`: its strokes onto a half-size layer, blurred,
    // tinted, laid under. The layer is only their box and the blur's reach: past 3 box radii it stays clear.
    void shadowed(QPainter& p, const QSize& size, const QRectF& bounds, double blur, const QColor& color, const Draw& draw) {
      const int reach = int(3 * (blur / 4 + 1)) + 2;
      const QRect cut = QRectF(bounds.topLeft() / 2, bounds.size() / 2).toAlignedRect().adjusted(-reach, -reach, reach, reach) &
                        QRect(QPoint(0, 0), size / 2);
      if (cut.isEmpty()) return draw(p);
      QImage layer(cut.size(), QImage::Format_ARGB32_Premultiplied);
      layer.fill(Qt::transparent);
      {
        QPainter lp(&layer);
        lp.setRenderHint(QPainter::Antialiasing);
        lp.translate(-cut.topLeft());
        lp.scale(0.5, 0.5);
        draw(lp);
        lp.setCompositionMode(QPainter::CompositionMode_SourceIn);
        lp.resetTransform();
        lp.fillRect(layer.rect(), color);
      }
      rwBlur(layer, blur / 4);
      p.drawImage(QRect(cut.topLeft() * 2, cut.size() * 2), layer);
      draw(p);
    }

    QPen tube(const QColor& c, double width, double alpha) {
      QColor col = c;
      col.setAlphaF(float(alpha));
      return QPen(col, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    }

    // scenery.js neon(): a wide faint stroke under the bright one, both casting the glow.
    void neon(QPainter& p, const QSize& size, const QPainterPath& path, const QColor& color, double width, double glow) {
      const double half = width * 1.5 + 1;   // the wide stroke's round cap, and its edge's antialiasing
      shadowed(p, size, path.boundingRect().adjusted(-half, -half, half, half), glow, color, [&](QPainter& q) {
        q.setBrush(Qt::NoBrush);
        q.strokePath(path, tube(color, width * 3, 0.35));
        q.strokePath(path, tube(color, width, 1));
      });
    }

    void paintSky(QPainter& p, int w, int h) {
      const RetrowaveImage& m = retrowaveConfig().image;
      const double top = rwHorizonY(h);
      p.fillRect(QRectF(0, 0, w, top), vertical(0, top, m.sky));
      const QVector<RwStar> stars = rwStars(w, h);
      for (int i = 0; i < stars.size(); ++i) {
        const RwStar& s = stars[i];
        p.setOpacity(s.alpha);
        p.setPen(Qt::NoPen);
        p.setBrush(m.starColor);
        p.drawEllipse(QPointF(s.x, s.y), s.r, s.r);
        if (i >= m.sparkles) continue;
        const double r = 4 + 5 * rwNoise(i, 5);   // image.js sparkle: the brightest stars' four-point glint
        p.setPen(QPen(m.starColor, 1));
        p.drawLine(QPointF(s.x - r, s.y), QPointF(s.x + r, s.y));
        p.drawLine(QPointF(s.x, s.y - r), QPointF(s.x, s.y + r));
      }
      p.setOpacity(1);
    }

    // The disc glows, then the slits are painted in the sky's own gradient, so they read as cut through.
    void paintSun(QPainter& p, int w, int h) {
      const RetrowaveImage& m = retrowaveConfig().image;
      const RwSun s = rwSun(w, h);
      QPainterPath disc;
      disc.addEllipse(QPointF(s.cx, s.cy), s.r, s.r);
      shadowed(p, QSize(w, h), disc.boundingRect().adjusted(-1, -1, 1, 1), h * m.sunGlowShare, m.sunGlow, [&](QPainter& q) { q.fillPath(disc, vertical(s.cy - s.r, s.cy + s.r, m.sunStops)); });
      p.save();
      QPainterPath cut;
      cut.addEllipse(QPointF(s.cx, s.cy), s.r + 1, s.r + 1);
      p.setClipPath(cut);
      const QLinearGradient sky = vertical(0, rwHorizonY(h), m.sky);
      for (const RwBand& b : rwSunBands(w, h)) p.fillRect(QRectF(s.cx - s.r - 1, b.y, 2 * s.r + 2, b.h), sky);
      p.restore();
    }

    void paintRidges(QPainter& p, int w, int h, const RwRidges& set) {
      for (const QVector<QPointF>& ridge : set.ridges) {
        const RwWire wire = rwRidgeWire(ridge, w, h);
        p.fillPath(polyline(wire.outline, true), set.fill);
        QPainterPath struts;
        for (const auto& [a, b] : wire.wires) { struts.moveTo(a); struts.lineTo(b); }
        neon(p, QSize(w, h), struts, set.wire, 1, 6);
        neon(p, QSize(w, h), polyline(wire.peaks, false), set.edge, 2, 12);
      }
    }

    // The ground and its grid twice (a wide faint glow, then the bright core), the middle rays in the centre colour.
    void paintFloor(QPainter& p, int w, int h) {
      const RetrowaveImage& m = retrowaveConfig().image;
      const double top = rwHorizonY(h);
      const RwFloor floor = rwFloor(w, h);
      p.fillRect(QRectF(0, top, w, h - top), vertical(top, h, m.floor));
      p.save();
      p.setClipRect(QRectF(0, top, w, h - top));
      QPainterPath side, middle;
      for (double y : floor.ys) { side.moveTo(0, y); side.lineTo(w, y); }
      for (const RwRay& r : floor.rays) { (r.center ? middle : side).moveTo(r.x0, r.y0); (r.center ? middle : side).lineTo(r.x1, r.y1); }
      p.strokePath(side, tube(m.gridGlow, m.glowWidth, 0.35));
      p.strokePath(side, tube(m.gridColor, m.lineWidth, 0.95));
      shadowed(p, QSize(w, h), middle.boundingRect().adjusted(-m.lineWidth - 2, -m.lineWidth - 2, m.lineWidth + 2, m.lineWidth + 2), 10, m.gridCenter, [&](QPainter& q) { q.strokePath(middle, tube(m.gridCenter, m.lineWidth + 0.4, 1)); });
      p.restore();
    }

    void paintHorizon(QPainter& p, int w, int h) {
      const RetrowaveImage& m = retrowaveConfig().image;
      const double top = rwHorizonY(h);
      const QRectF line(0, top - 1, w, 2.5);
      shadowed(p, QSize(w, h), line.adjusted(-1, -1, 1, 1), 18, m.gridColor, [&](QPainter& q) { q.fillRect(line, m.horizon); });
    }

    void paintPalmsAndTriangles(QPainter& p, int w, int h) {
      const RetrowaveImage& m = retrowaveConfig().image;
      for (const RwPalm& palm : m.palms) {
        const RwPalmShape shape = rwPalm(palm, w, h);
        neon(p, QSize(w, h), polyline(shape.trunk, false), m.palmColor, 2.2, 10);
        QPainterPath leaves;
        for (const QVector<QPointF>& leaf : shape.leaves) leaves.addPath(polyline(leaf, false));
        neon(p, QSize(w, h), leaves, m.palmColor, 1.6, 10);
      }
      for (const QVector<QPointF>& tri : rwTriangles(w, h)) {
        neon(p, QSize(w, h), polyline(tri, true), m.triGlow, 3, 14);
        neon(p, QSize(w, h), polyline(tri, true), m.triColor, 1.2, 4);
      }
    }
  }  // namespace

  QImage paintRetrowaveImage() {
    const RetrowaveImage& m = retrowaveConfig().image;
    const int w = m.width, h = m.height;
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(Qt::black);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    paintSky(p, w, h);
    paintSun(p, w, h);
    paintRidges(p, w, h, m.mountains);
    paintFloor(p, w, h);
    paintHorizon(p, w, h);
    paintRidges(p, w, h, m.hills);
    paintPalmsAndTriangles(p, w, h);
    p.end();
    return img;
  }

}  // namespace stencil::support
