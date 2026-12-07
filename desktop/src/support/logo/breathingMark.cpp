#include "breathingMark.hpp"

#include "../LruCache.hpp"
#include "../retrowave/glow.hpp"
#include "../skin/silhouette.hpp"

#include <QImage>
#include <QPainter>

namespace stencil::support {

  namespace {
    constexpr int PAD = 20;            // logical px round the mark: the widest glow's 3 sigma
    constexpr int SHADOWS_KEPT = 24;   // three per mark, colour and size: the accent picker cycles a handful

    // The mark's own shape in `ink`, blurred, `dy` px down, on a canvas PAD wider each side.
    QImage shadowOf(const QPixmap& pm, const QSizeF& size, const QColor& ink, double blur, double dy) {
      static stencil::gui::LruCache<size_t, QImage> kept(SHADOWS_KEPT);
      const qreal dpr = pm.devicePixelRatio();
      const size_t key = qHashMulti(0, pm.cacheKey(), size.width(), ink.rgba(), blur, dy, dpr);
      if (const QImage* hit = kept.find(key)) return *hit;
      QImage img(((size + QSizeF(2 * PAD, 2 * PAD)) * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
      img.fill(Qt::transparent);
      {
        QPainter p(&img);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawPixmap(QRectF(QPointF(PAD, PAD + dy) * dpr, size * dpr), pm, QRectF(pm.rect()));
      }
      img = silhouetteOf(img, ink);
      rwBlur(img, blur / 2 * dpr, false);
      img.setDevicePixelRatio(dpr);
      return kept.insert(key, img);
    }

    void stamp(QPainter& p, const QImage& img, const QRectF& rest, double opacity) {
      if (opacity <= 0.001) return;
      p.setOpacity(opacity);
      p.drawImage(QRectF(rest.topLeft() - QPointF(PAD, PAD), rest.size() + QSizeF(2 * PAD, 2 * PAD)), img);
    }
  }  // namespace

  void paintBreathingMark(QPainter& p, const QPixmap& pm, const QPointF& centre, const QSizeF& size, double rise,
                          double breath, const MarkBreath& look) {
    if (pm.isNull()) return;
    const QRectF rest(centre - QPointF(size.width() / 2, size.height() / 2), size);
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const double grow = 1 + (look.grow - 1) * rise;
    p.translate(centre);
    p.scale(grow, grow);
    p.translate(-centre);
    stamp(p, shadowOf(pm, size, look.rest, look.restBlur, look.restDy), rest, 1 - rise);
    stamp(p, shadowOf(pm, size, look.lo, look.loBlur, 0), rest, rise * (1 - breath));
    stamp(p, shadowOf(pm, size, look.hi, look.hiBlur, 0), rest, rise * breath);
    p.setOpacity(1);
    p.drawPixmap(rest, pm, QRectF(pm.rect()));
    p.restore();
  }

}  // namespace stencil::support
