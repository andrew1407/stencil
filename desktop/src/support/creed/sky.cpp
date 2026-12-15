#include "sky.hpp"

#include "rules.hpp"
#include "sea.hpp"
#include "../haze/noise.hpp"
#include "../retrowave/glow.hpp"
#include "../retrowave/tokens.hpp"

#include <QLinearGradient>
#include <QImage>
#include <QRadialGradient>

#include <cmath>
#include <memory>

namespace stencil::support {

  namespace {
    constexpr int FOG_TILE = 480;
    constexpr double FOG_MS = 52000, FAR_MS = 80000, NEAR_MS = 64000;
    constexpr int NEAR_TILE = 1320;

    QColor clear(QColor c) {
      c.setAlpha(0);
      return c;
    }

    std::unique_ptr<CreedSea>& seaSlot() {
      static std::unique_ptr<CreedSea> sea;
      return sea;
    }

    CreedSea& seaFor(const CreedTokens& t) {
      std::unique_ptr<CreedSea>& sea = seaSlot();
      if (!sea || !sea->isFor(t.moteNear, t.mote, t.moteFar)) sea = std::make_unique<CreedSea>(t.moteNear, t.mote, t.moteFar);
      return *sea;
    }

    const QImage& fogTile() {
      static const QImage fog = hazeTile({FOG_TILE, 0.005, 3, 11, {0.78, 0.93, 0.91}, 0.75, -0.22});
      return fog;
    }

    void tiled(QPainter& p, const QRect& clip, const QImage& tile, const QPointF& origin, double opacity) {
      QBrush brush(tile);
      brush.setTransform(QTransform::fromTranslate(origin.x(), origin.y()));
      p.save();
      p.setOpacity(opacity);
      p.fillRect(clip, brush);
      p.restore();
    }

    // radial-gradient(ellipse rx ry at c, inner at `from`, outer at 1).
    void ellipse(QPainter& p, const QRect& clip, const QPointF& c, double rx, double ry, const QColor& inner, double from, const QColor& outer) {
      if (rx < 1 || ry < 1) return;
      QRadialGradient g(QPointF(0, 0), 1);
      g.setColorAt(0, inner);
      g.setColorAt(from, inner);
      g.setColorAt(1, outer);
      QBrush brush(g);
      brush.setTransform(QTransform::fromScale(rx, ry) * QTransform::fromTranslate(c.x(), c.y()));
      p.fillRect(clip, brush);
    }
  }  // namespace

  QPointF creedRise(qint64 ms, double loopMs, double tile, double sway) {
    if (ms <= 0) return {0, 0};
    const double u = std::fmod(double(ms), loopMs) / loopMs, q = u * 4, k = q - std::floor(q);
    const double at[5] = {0, sway, 0, -sway, 0};
    const int i = std::min(3, int(q));
    return {at[i] + (at[i + 1] - at[i]) * k, -tile * u};
  }

  const QImage& creedMoteSheet(const QColor& color, int side) {
    static QImage kept[2];
    static QRgb colors[2] = {0, 0};
    const int slot = side == creedConfig().drift.tile ? 0 : 1;
    if (!kept[slot].isNull() && colors[slot] == color.rgba()) return kept[slot];
    const CrSheet& spec = creedConfig().drift;
    QImage img(spec.tile, spec.tile, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    {
      QPainter p(&img);
      p.setRenderHint(QPainter::Antialiasing);
      p.setPen(Qt::NoPen);
      for (const CrDisc& d : sheetDiscs(spec)) {
        p.setBrush(rwAlpha(color, d.alpha));
        p.drawEllipse(QPointF(d.x, d.y), d.r, d.r);
      }
    }
    rwBlur(img, spec.blur, false);
    kept[slot] = side == spec.tile ? img : img.scaled(side, side, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    colors[slot] = color.rgba();
    return kept[slot];
  }

  int creedSeaCount() { return seaSlot() ? 1 : 0; }

  void releaseCreedSea() { seaSlot().reset(); }

  void paintCreedSky(QPainter& p, const QRect& area, const QRect& clip, const CreedTokens& t, qint64 ms) {
    const QRect box = clip & area;
    QLinearGradient body(0, area.top(), 0, area.bottom());
    const std::pair<double, QColor> stops[] = {{0, t.abyss}, {0.22, t.deep}, {0.4, t.sea}, {0.47, t.seaHi},
                                               {0.55, t.sea}, {0.82, t.deep}, {1, t.abyss}};
    for (const auto& [at, c] : stops) body.setColorAt(at, c);
    p.fillRect(box, body);
    const qreal dpr = p.device() ? p.device()->devicePixelRatioF() : 1;
    CreedSea& sea = seaFor(t);
    const QImage& layer = sea.frame(ms / 1000.0, area.size(), dpr);
    // Only the band the motes lie in is stretched to the device: the clear rest cost the stretch half its time.
    const QRectF part = sea.litRect().adjusted(-2, -2, 2, 2) & QRectF(box.translated(-area.topLeft()));
    const qreal s = layer.devicePixelRatio();
    if (!part.isEmpty()) p.drawImage(part.translated(area.topLeft()), layer, QRectF(part.topLeft() * s, part.size() * s));
    const double fogDrift = ms > 0 ? std::fmod(double(ms), FOG_MS) / FOG_MS * FOG_TILE : 0;
    tiled(p, box, fogTile(), QPointF(area.left() - FOG_TILE + fogDrift, area.top() - 0.1 * area.height()), 0.5);
    const double w = area.width(), h = area.height();
    ellipse(p, box, QPointF(area.left() + w / 2, area.top() + h * 0.47), w * 0.9, h * 0.07, rwAlpha(t.mote, 0.34), 0, clear(t.mote));
    const QColor shade(0, 10, 12, 128);
    ellipse(p, box, QPointF(area.left() + w / 2, area.top() + h * 0.45), w * 0.5 * std::sqrt(2.0), h * 0.55 * std::sqrt(2.0),
            clear(shade), 0.5, shade);
    const int farTile = creedConfig().drift.tile;
    const QPointF far = creedRise(ms, FAR_MS, farTile, 14), near = creedRise(ms, NEAR_MS, NEAR_TILE, -18);
    tiled(p, box, creedMoteSheet(t.mote, farTile), QPointF(area.left() - 20 + far.x(), area.top() + far.y()), 1);
    tiled(p, box, creedMoteSheet(t.mote, NEAR_TILE),
          QPointF(area.left() - 20 + 410 + near.x(), area.top() + 230 + near.y()), 0.6);
  }

}  // namespace stencil::support
