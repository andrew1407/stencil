#include "picture.hpp"

#include "config.hpp"
#include "../retrowave/glow.hpp"

#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>

#include <cmath>

namespace stencil::support {

  namespace {
    const QPointF S_POINTS[] = {{44, 20}, {32, 16}, {20, 24}, {32, 32}, {44, 40}, {32, 48}, {20, 44}};   // the mark's S, 64 grid

    QFont face(int weight, double px) {
      QFont f(QStringLiteral("Segoe UI"));
      f.setFamilies({QStringLiteral("Segoe UI"), QStringLiteral("Helvetica Neue"), QStringLiteral("Arial")});
      f.setWeight(QFont::Weight(weight));
      f.setPixelSize(std::max(1, int(std::round(px))));
      return f;
    }

    // canvas shadowBlur 18, shadowOffsetY 6 in rgba(0,0,0,.45): a Gaussian of sigma 9 under the tile.
    void dropUnder(QPainter& p, const QRectF& r, QSize canvas) {
      constexpr int REACH = 28;   // past the blur's three 9 px box passes the layer stays clear
      const QRect cut = r.translated(0, 6).toAlignedRect().adjusted(-REACH, -REACH, REACH, REACH) & QRect(QPoint(), canvas);
      if (cut.isEmpty()) return;
      QImage shade(cut.size(), QImage::Format_ARGB32_Premultiplied);
      shade.fill(Qt::transparent);
      {
        QPainter q(&shade);
        q.translate(-cut.topLeft());
        q.fillRect(r.translated(0, 6), QColor(0, 0, 0, 115));
      }
      rwBlur(shade, 9, false);
      p.drawImage(cut.topLeft(), shade);
    }

    void paintTile(QPainter& p, const FlTileRect& t, const FeelStencilConfig& c, QSize canvas) {
      if (t.focus) dropUnder(p, t.rect, canvas);
      QLinearGradient g(t.rect.topLeft(), t.rect.bottomRight());
      g.setColorAt(0, QColor(t.dark ? c.dark : c.tile[0]));
      g.setColorAt(1, QColor(t.dark ? c.dark : c.tile[1]));
      p.fillRect(t.rect, g);
      if (t.focus) {
        p.setPen(QPen(QColor(255, 255, 255, 230), 2));
        p.setBrush(Qt::NoBrush);
        p.drawRect(t.rect.adjusted(1, 1, -1, -1));
      }
      if (t.label.isEmpty()) return;
      p.setPen(Qt::white);
      p.setFont(face(500, t.rect.height() * 0.12));
      p.drawText(QPointF(t.rect.x() + t.rect.width() * 0.07, t.rect.y() + t.rect.height() * 0.88), t.label);
    }

    void paintOrb(QPainter& p, const QPointF& c, double r, const QColor& ink) {
      QRadialGradient orb(c, r * 1.1, c - QPointF(r * 0.25, r * 0.4));
      orb.setColorAt(0, QColor("#ffffff"));
      orb.setColorAt(0.5, QColor("#dcdfe2"));
      orb.setColorAt(1, QColor("#868b91"));
      p.setPen(Qt::NoPen);
      p.setBrush(orb);
      p.drawEllipse(c, r, r);
      QPolygonF points;
      for (const QPointF& s : S_POINTS) points << c + (s - QPointF(32, 32)) / 29 * r;
      p.setPen(QPen(ink, r * 0.17, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      p.setBrush(Qt::NoBrush);
      p.drawPolyline(points);
      p.setPen(Qt::NoPen);
      p.setBrush(ink);
      for (const QPointF& pt : points) p.drawEllipse(pt, r * 0.11, r * 0.11);
    }
  }  // namespace

  QImage paintFeelStencilImage() {
    const FeelStencilConfig& c = feelStencilConfig();
    const int w = c.width, h = c.height;
    QImage out(w, h, QImage::Format_ARGB32_Premultiplied);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    QLinearGradient ground(0, 0, 0, h);
    for (const auto& [color, at] : c.ground) ground.setColorAt(at, QColor(color));
    p.fillRect(QRect(0, 0, w, h), ground);
    const QFont pivot = face(300, h * 0.05);
    p.setFont(pivot);
    double x = w * 0.13;
    for (int i = 0; i < c.pivots.size(); ++i) {
      p.setPen(i ? QColor(255, 255, 255, 115) : QColor(Qt::white));
      p.drawText(QPointF(x, h * c.pivotYShare), c.pivots.at(i));
      x += QFontMetricsF(pivot).horizontalAdvance(c.pivots.at(i)) + w * 0.035;
    }
    for (const FlTileRect& t : flTileRects(w, h)) paintTile(p, t, c, out.size());
    paintOrb(p, QPointF(w * c.orbX, h * c.orbY), h * c.orbR, QColor(c.tile[1]));
    const QFont caption = face(400, h * 0.026);
    p.setFont(caption);
    p.setPen(QColor(255, 255, 255, 199));
    p.drawText(QPointF(w / 2.0 - QFontMetricsF(caption).horizontalAdvance(c.caption) / 2, h * c.captionY), c.caption);
    p.end();
    return out.convertToFormat(QImage::Format_RGB32);
  }

}  // namespace stencil::support
