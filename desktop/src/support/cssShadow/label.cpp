#include "label.hpp"

#include "../LruCache.hpp"
#include "../retrowave/glow.hpp"

#include <QPaintDevice>
#include <QPainter>

#include <cmath>

namespace stencil::support {

  namespace {
    gui::LruCache<QString, QImage>& copies() {
      static gui::LruCache<QString, QImage> kept(64);
      return kept;
    }
  }  // namespace

  void drawTextShadow(QPainter& p, const QRectF& box, int flags, const QString& text, const QVector<TextShadow>& layers) {
    const qreal scale = (p.device() ? p.device()->devicePixelRatioF() : 1) * std::hypot(p.transform().m11(), p.transform().m12());
    for (const TextShadow& l : layers) {
      if (l.blur <= 0) {
        p.save();
        p.setPen(l.color);
        p.drawText(box.translated(l.at), flags, text);
        p.restore();
        continue;
      }
      const double pad = std::ceil(l.blur * 1.5 + 2);
      const QString name = QStringList{text, p.font().toString(), QString::number(l.color.rgba()), QString::number(l.blur),
                                       QString::number(box.width()), QString::number(box.height()), QString::number(flags),
                                       QString::number(scale)}.join(QChar(0x1f));
      const QImage* copy = copies().find(name);
      if (!copy) {
        QImage img(QSize(int(std::ceil((box.width() + 2 * pad) * scale)), int(std::ceil((box.height() + 2 * pad) * scale))),
                   QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        {
          QPainter q(&img);
          q.scale(scale, scale);
          q.setFont(p.font());
          q.setPen(l.color);
          q.drawText(QRectF(pad, pad, box.width(), box.height()), flags, text);
        }
        rwBlur(img, l.blur / 2 * scale, false);
        img.setDevicePixelRatio(scale);
        copy = &copies().insert(name, img);
      }
      p.drawImage(box.topLeft() + l.at - QPointF(pad, pad), *copy);
    }
  }

}  // namespace stencil::support
