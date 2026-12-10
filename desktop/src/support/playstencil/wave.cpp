#include "wave.hpp"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>

#include <cmath>
#include <functional>

namespace stencil::support {

  namespace {
    constexpr double PI = 3.14159265358979323846;

    void strokeCurve(QPainter& p, const std::function<double(double)>& at, int w, int h, int steps) {
      QPainterPath path;
      for (int n = 0; n <= steps; ++n) {
        const double u = double(n) / steps;
        if (n) path.lineTo(u * w, at(u) * h);
        else path.moveTo(0, at(u) * h);
      }
      p.drawPath(path);
    }

    // `color` in the middle and nothing at either edge.
    QLinearGradient edgeFade(int w, const QColor& color) {
      QColor clear = color;
      clear.setAlpha(0);
      QLinearGradient g(0, 0, w, 0);
      g.setColorAt(0, clear);
      g.setColorAt(0.18, color);
      g.setColorAt(0.82, color);
      g.setColorAt(1, clear);
      return g;
    }

    // The ribbons' soft bands on a quarter-size layer, laid smoothed: a blur this wide hides the scale, at a tenth the fill.
    void paintGlow(QPainter& p, const QBrush& ink, double t, int w, int h, const PsWaveSpec& spec, bool light) {
      constexpr double SCALE = 0.25;
      QImage layer(QSize(int(std::ceil(w * SCALE)), int(std::ceil(h * SCALE))), QImage::Format_ARGB32_Premultiplied);
      layer.fill(Qt::transparent);
      {
        QPainter g(&layer);
        g.setRenderHint(QPainter::Antialiasing);
        g.scale(SCALE, SCALE);
        g.setCompositionMode(light ? QPainter::CompositionMode_Plus : QPainter::CompositionMode_SourceOver);
        for (const PsRibbon& r : spec.ribbons) {
          g.setOpacity(r.glowAlpha);
          for (const double k : {1.0, 0.55, 0.25}) {
            g.setPen(QPen(ink, r.glowWidthShare * h * k, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            strokeCurve(g, [&r, t](double u) { return psCentreAt(r, u, t); }, w, h, spec.steps / 4);
          }
        }
      }
      p.save();
      p.setOpacity(1);
      p.setRenderHint(QPainter::SmoothPixmapTransform);
      p.drawImage(QRectF(0, 0, w, h), layer);
      p.restore();
    }
  }  // namespace

  void paintPlayStencilWave(QPainter& p, const QVector<PsSparkleSeed>& seeds, const QColor& color, double t, int w, int h,
                            const PsWaveSpec& spec, bool light) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setCompositionMode(light ? QPainter::CompositionMode_Plus : QPainter::CompositionMode_SourceOver);
    p.setBrush(Qt::NoBrush);
    // The ribbons in a flat ink, faded at both ends once at the close: the fade per stroke was half the frame.
    const QBrush ink(color);
    paintGlow(p, ink, t, w, h, spec, light);
    for (const PsRibbon& r : spec.ribbons) {
      // A hairline at the strand's device width in alpha: the raster engine's fast path, ~10x a 1.5 px stroke's cost.
      const double px = r.width * p.transform().m11();
      QPen pen(ink, std::min(px, 1.0), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
      pen.setCosmetic(true);
      p.setPen(pen);
      for (int i = 0; i < r.strands; ++i) {
        // The middle strands are the brightest, as the ribbon's core catches the light.
        p.setOpacity(std::min(1.0, r.alpha * std::max(px, 1.0) * (0.45 + 0.55 * std::sin((PI * (i + 0.5)) / r.strands))));
        strokeCurve(p, [&r, i, t](double u) { return psStrandAt(r, i, u, t); }, w, h, spec.steps);
      }
    }
    p.setOpacity(1);
    p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
    const QLinearGradient fade = edgeFade(w, Qt::black);   // whole from .18 to .82: only the two ends change
    p.fillRect(QRectF(0, 0, w * 0.18, h), fade);
    p.fillRect(QRectF(w * 0.82, 0, w * 0.18, h), fade);
    p.setCompositionMode(light ? QPainter::CompositionMode_Plus : QPainter::CompositionMode_SourceOver);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    for (const PsSparkleSeed& s : seeds) {
      if (spec.ribbons.isEmpty()) break;
      const PsSparkle sp = psSparkleAt(s, t, w, h, spec.sparkles, spec.ribbons.first());
      if (sp.alpha <= 0.01) continue;
      p.setOpacity(sp.alpha);
      p.drawEllipse(QPointF(sp.x, sp.y), sp.r, sp.r);
      p.setOpacity(sp.alpha * 0.25);
      p.drawEllipse(QPointF(sp.x, sp.y), sp.r * 3, sp.r * 3);
    }
    p.restore();
  }

  QImage paintPlayStencilImage() {
    const PlayStencilConfig& c = playStencilConfig();
    const int w = c.width, h = c.height;
    QImage out(w, h, QImage::Format_ARGB32_Premultiplied);
    QPainter p(&out);
    QLinearGradient sky(0, 0, 0, h);
    for (const auto& [color, at] : c.sky) sky.setColorAt(at, QColor(color));
    p.fillRect(QRect(0, 0, w, h), sky);
    QRadialGradient sheen(QPointF(w * 0.8, 0), w * 0.7);
    sheen.setColorAt(0, QColor(255, 255, 255, 77));
    sheen.setColorAt(1, QColor(255, 255, 255, 0));
    p.fillRect(QRect(0, 0, w, h), sheen);
    // The wave adds as light on a cleared layer of its own, then lies over the wash.
    QImage layer(w, h, QImage::Format_ARGB32_Premultiplied);
    layer.fill(Qt::transparent);
    {
      QPainter lp(&layer);
      paintPlayStencilWave(lp, psSparkleSeeds(c.wave.sparkles), Qt::white, c.imageT, w, h, c.wave);
    }
    p.drawImage(0, 0, layer);
    p.end();
    return out.convertToFormat(QImage::Format_RGB32);
  }

}  // namespace stencil::support
