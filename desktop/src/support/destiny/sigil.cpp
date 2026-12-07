#include "sigil.hpp"

#include "config.hpp"
#include "rules.hpp"
#include "../retrowave/glow.hpp"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>

#include <cmath>

namespace stencil::support {

  namespace {
    constexpr double PI = 3.14159265358979323846;

    // Embers add their light (canvas 'lighter'): a soft wide glow under each, then its bright core.
    void paintEmbers(QPainter& p, const QVector<Ember>& embers, double glow, double glowAlpha) {
      p.save();
      p.setCompositionMode(QPainter::CompositionMode_Plus);
      p.setPen(Qt::NoPen);
      for (const Ember& e : embers) {
        p.save();
        p.translate(e.x, e.y);
        p.rotate(e.rot * 180 / PI);
        p.setBrush(QColor(e.color));
        if (glow > 1) {
          p.setOpacity(e.alpha * glowAlpha);
          p.drawEllipse(QPointF(0, 0), e.len * glow / 2, e.wid * glow / 2);
        }
        p.setOpacity(e.alpha);
        p.drawEllipse(QPointF(0, 0), e.len / 2, e.wid / 2);
        p.restore();
      }
      p.restore();
    }

    void paintHalo(QPainter& p, int w, int h) {
      const DestinyImage& img = destinyConfig().image;
      QRadialGradient g(QPointF(w * img.burst.cxShare, h * img.burst.cyShare), h * img.halo.rShare);
      for (const auto& [color, stop] : img.halo.colors) g.setColorAt(stop, QColor(color));
      p.save();
      p.setOpacity(img.halo.alpha);
      p.fillRect(QRect(0, 0, w, h), g);
      p.restore();
    }

    QPolygonF closed(const QVector<QPointF>& pts) { return QPolygonF(pts); }

    void paintSigil(QPainter& p, int w, int h) {
      const DsSigil& S = destinyConfig().image.sigil;
      const SigilTriangle tri = sigilTriangle(w, h);
      p.save();   // the swirl, held inside the inner triangle
      QPainterPath inner;
      inner.addPolygon(closed(tri.inner));
      inner.closeSubpath();
      p.setClipPath(inner);
      paintEmbers(p, swirlEmbers(w, h), 2.2, 0.25);
      p.restore();
      QPainterPath band;   // the outer triangle less the inner, wound the other way
      band.setFillRule(Qt::WindingFill);
      band.addPolygon(closed(tri.outer));
      band.closeSubpath();
      QVector<QPointF> back(tri.inner.rbegin(), tri.inner.rend());
      band.addPolygon(closed(back));
      band.closeSubpath();
      p.save();
      p.setRenderHint(QPainter::Antialiasing);
      p.strokePath(band, QPen(S.rim, S.rimWidth, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
      QImage layer(w, h, QImage::Format_ARGB32_Premultiplied);   // the band's shadow: its shape in the glow, blurred
      layer.fill(Qt::transparent);
      {
        QPainter q(&layer);
        q.setRenderHint(QPainter::Antialiasing);
        q.fillPath(band, S.glow);
      }
      rwBlur(layer, h * S.glowShare / 2, false);
      p.drawImage(0, 0, layer);
      QLinearGradient g(0, tri.cy - tri.R, 0, tri.cy + tri.R / 2);
      for (const auto& [color, stop] : S.fill) g.setColorAt(stop, QColor(color));
      p.fillPath(band, g);
      p.restore();
    }
  }  // namespace

  QImage paintDestinyImage() {
    const DestinyImage& img = destinyConfig().image;
    const int w = img.width, h = img.height;
    QImage out(w, h, QImage::Format_ARGB32_Premultiplied);
    out.fill(img.background);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    paintHalo(p, w, h);
    paintEmbers(p, burstEmbers(w, h), img.burst.glow, img.burst.glowAlpha);
    paintSigil(p, w, h);
    p.end();
    return out.convertToFormat(QImage::Format_RGB32);
  }

}  // namespace stencil::support
