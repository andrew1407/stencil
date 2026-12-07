#include "horizon.hpp"

#include "rules.hpp"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>

namespace stencil::support {

  namespace {
    QColor clear(QColor c) {
      c.setAlpha(0);
      return c;
    }

    // A soft disc: `color` out to `core` of its radius, fading to nothing at its rim.
    void softDisc(QPainter& p, const CrDisc& d, const QColor& color, double core = 0) {
      if (d.r <= 0) return;
      QRadialGradient g(QPointF(d.x, d.y), d.r);
      g.setColorAt(0, color);
      g.setColorAt(core, color);
      g.setColorAt(1, clear(color));
      p.setOpacity(d.alpha);
      p.setBrush(g);
      p.drawEllipse(QPointF(d.x, d.y), d.r, d.r);
    }

    void paintSky(QPainter& p, int w, int h) {
      QLinearGradient g(0, 0, 0, h);
      for (const auto& [color, at] : creedConfig().image.sky) g.setColorAt(at, QColor(color));
      p.fillRect(QRect(0, 0, w, h), g);
    }

    void paintGlow(QPainter& p, int w, int h) {
      const CreedImage& img = creedConfig().image;
      const CrGlow& G = img.glow;
      const double hy = h * img.horizonShare, half = h * G.heightShare;
      QLinearGradient band(0, hy - half, 0, hy + half);
      band.setColorAt(0, clear(G.color));
      band.setColorAt(0.5, G.color);
      band.setColorAt(1, clear(G.color));
      p.setOpacity(G.alpha);
      p.fillRect(QRectF(0, hy - half, w, 2 * half), band);
      QLinearGradient line(0, 0, w, 0);
      line.setColorAt(0, clear(G.color));
      line.setColorAt(0.5, G.color);
      line.setColorAt(1, clear(G.color));
      QPainterPath wave;   // the line rides a gentle wave, as the page's horizon does
      const QVector<QPointF> pts = wavePoints(w / 2.0, hy, creedConfig().field.swellPx * 0.6);
      wave.moveTo(pts.first());
      for (const QPointF& pt : pts) wave.lineTo(pt);
      p.setOpacity(G.lineAlpha);
      p.strokePath(wave, QPen(QBrush(line), 2));
    }

    void paintSea(QPainter& p, int w, int h) {
      const CrSea& S = creedConfig().image.sea;
      for (const CrMote& m : seaMotes(w, h)) {
        p.setBrush(QColor(m.color));
        p.setOpacity(m.alpha * S.glowAlpha);
        p.drawEllipse(QPointF(m.x, m.y), m.r * S.glow, m.r * S.glow);
        p.setOpacity(m.alpha);
        p.drawEllipse(QPointF(m.x, m.y), m.r, m.r);
      }
    }
  }  // namespace

  QImage paintCreedImage() {
    const CreedImage& img = creedConfig().image;
    const int w = img.width, h = img.height;
    QImage out(w, h, QImage::Format_ARGB32_Premultiplied);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    paintSky(p, w, h);
    p.setCompositionMode(QPainter::CompositionMode_Plus);
    p.setPen(Qt::NoPen);
    for (const CrDisc& d : hazeBlobs(w, h)) softDisc(p, d, img.haze.color);
    paintGlow(p, w, h);
    p.setPen(Qt::NoPen);
    paintSea(p, w, h);
    for (const CrDisc& d : bokehDiscs(w, h)) softDisc(p, d, img.bokeh.color, 0.55);
    p.end();
    return out.convertToFormat(QImage::Format_RGB32);
  }

}  // namespace stencil::support
