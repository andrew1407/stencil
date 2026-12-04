#include "mark.hpp"

#include "inks.hpp"
#include "../LruCache.hpp"
#include "../retrowave/glow.hpp"
#include "../skin/silhouette.hpp"

#include <QImage>
#include <QPainter>

namespace stencil::support {

  namespace {
    constexpr int PAD = 16;   // logical px round the mark: the 8px glow's reach and the drop's 2px
    constexpr int SHADOWS_KEPT = 16;   // one per mark, pink and size: the accent picker cycles a handful

    struct ShadowKey {
      qint64 art;
      QRgb pink;
      double width;
      bool operator==(const ShadowKey& o) const { return art == o.art && pink == o.pink && width == o.width; }
    };
    size_t qHash(const ShadowKey& k, size_t seed = 0) { return qHashMulti(seed, k.art, k.pink, k.width); }

    // The two shadows without the mark, at the mark's own dots: the glow is of the mark and its drop together, as the
    // CSS chain filters the first shadow's result.
    QImage shadowsOf(const QPixmap& pm, const QSizeF& size, const QColor& pink) {
      const qreal dpr = pm.devicePixelRatio();
      const QSize full = ((size + QSizeF(2 * PAD, 2 * PAD)) * dpr).toSize();
      QImage mark(full, QImage::Format_ARGB32_Premultiplied);
      mark.fill(Qt::transparent);
      {
        QPainter p(&mark);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawPixmap(QRectF(QPointF(PAD, PAD) * dpr, size * dpr), pm, QRectF(pm.rect()));
      }
      QImage dropped(full, QImage::Format_ARGB32_Premultiplied);
      dropped.fill(Qt::transparent);
      const QImage black = silhouetteOf(mark, VC_BLACK);
      {
        QPainter p(&dropped);
        p.drawImage(QPointF(2, 2) * dpr, black);
        p.drawImage(0, 0, mark);
      }
      QColor glowInk = pink;
      glowInk.setAlphaF(0.7f);
      QImage glow = silhouetteOf(dropped, glowInk);
      rwBlur(glow, 4 * dpr);   // a blur radius of 8px is a 4px sigma
      QPainter p(&glow);
      p.drawImage(QPointF(2, 2) * dpr, black);
      p.end();
      glow.setDevicePixelRatio(dpr);
      return glow;
    }
  }  // namespace

  void paintViceMark(QPainter& p, const QPixmap& pm, const QPointF& centre, const QSizeF& size, double rise, const QColor& pink) {
    const QRectF rest(centre - QPointF(size.width() / 2, size.height() / 2), size);
    if (rise <= 0.001 || pm.isNull()) { p.drawPixmap(rest, pm, QRectF(pm.rect())); return; }
    static stencil::gui::LruCache<ShadowKey, QImage> kept(SHADOWS_KEPT);
    const ShadowKey key{pm.cacheKey(), pink.rgb(), size.width()};
    const QImage* shadows = kept.find(key);
    if (!shadows) shadows = &kept.insert(key, shadowsOf(pm, size, pink));
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.translate(centre);
    p.rotate(VC_MARK_TILT * rise);
    const double grow = 1 + (VC_MARK_GROW - 1) * rise;
    p.scale(grow, grow);
    p.translate(-centre);
    p.setOpacity(rise);
    p.drawImage(QRectF(rest.topLeft() - QPointF(PAD, PAD), size + QSizeF(2 * PAD, 2 * PAD)), *shadows);
    p.setOpacity(1);
    p.drawPixmap(rest, pm, QRectF(pm.rect()));
    p.restore();
  }

}  // namespace stencil::support
