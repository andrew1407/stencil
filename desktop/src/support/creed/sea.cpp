#include "sea.hpp"

#include <QPainter>
#include <QRadialGradient>

#include <algorithm>
#include <cmath>

namespace stencil::support {

  namespace {
    QColor withAlpha(const QColor& c, int a) {
      QColor out = c;
      out.setAlpha(a);
      return out;
    }
  }  // namespace

  QImage creedSprite(const QColor& color, bool soft) {
    const int side = CreedSea::SPRITE_PX;
    QImage img(side, side, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    const double m = side / 2.0;
    QRadialGradient g(QPointF(m, m), m);
    g.setColorAt(0, color);
    g.setColorAt(soft ? 0.7 : 0.18, color);
    g.setColorAt(soft ? 0.82 : 0.4, withAlpha(color, soft ? 0x88 : 0x55));
    g.setColorAt(1, withAlpha(color, 0));
    QPainter p(&img);
    p.fillRect(img.rect(), g);
    return img;
  }

  CreedSea::CreedSea(const QColor& near, const QColor& mid, const QColor& far) : spec(creedConfig().field), stops{near, mid, far} {
    spec.colors = {{near.name(), 0}, {mid.name(), 0.55}, {far.name(), 1}};
    motes = fieldMotes(spec);
    for (const QString& c : spriteColors(spec)) {
      sprites[0].push_back(creedSprite(QColor(c), false));
      sprites[1].push_back(creedSprite(QColor(c), true));
    }
  }

  bool CreedSea::isFor(const QColor& near, const QColor& mid, const QColor& far) const {
    return stops[0] == near && stops[1] == mid && stops[2] == far;
  }

  const QImage& CreedSea::frame(double t, const QSize& size, qreal dpr) {
    const qreal scale = std::min<qreal>(dpr, spec.dprMax);
    const QSize px(int(std::round(size.width() * scale)), int(std::round(size.height() * scale)));
    // The shell's gaps and the ground both paint one frame: the second, and any child's repaint, reuse the first.
    if (layer.size() == px && layer.devicePixelRatio() == scale && t == layerT) return layer;
    QPainter p;
    if (layer.size() != px) {
      layer = QImage(px, QImage::Format_ARGB32_Premultiplied);
      layer.fill(Qt::transparent);
      lit = QRectF();
    }
    layer.setDevicePixelRatio(scale);
    layerT = t;
    p.begin(&layer);
    // Only the last frame's motes are cleared: the sea lies below the horizon, the rest of the layer stays clear.
    p.setCompositionMode(QPainter::CompositionMode_Clear);
    p.fillRect(lit.toAlignedRect(), Qt::transparent);
    lit = QRectF();
    p.setCompositionMode(QPainter::CompositionMode_Plus);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const double w = size.width(), h = size.height();
    for (const FieldMote& m : motes) {
      const std::optional<FieldPoint> at = projectMote(m, t, w, h, spec);
      if (!at || at->alpha <= 0.01) continue;
      const bool soft = at->r > spec.softPx;
      const double d = (soft ? 2 : 4) * std::max(at->r, 0.6);
      p.setOpacity(soft ? at->alpha * spec.softAlpha : at->alpha);
      const QRectF disc(at->x - d / 2, at->y - d / 2, d, d);
      p.drawImage(disc, sprites[soft ? 1 : 0][spriteIndex(at->far, spec)]);
      lit |= disc.adjusted(-1, -1, 1, 1);
    }
    return layer;
  }

}  // namespace stencil::support
