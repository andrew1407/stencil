#include "glow.hpp"

#include "faces.hpp"
#include "../LruCache.hpp"

#include <QHash>
#include <QLabel>
#include <QPainterPath>
#include <QPixmap>
#include <QString>

#include <algorithm>
#include <cmath>
#include <vector>

namespace stencil::support {

  namespace {
    // One box pass of `r` along a line of `n` pixels `step` apart; past its ends the end pixel (`extend`) or nothing.
    void boxLine(QRgb* line, int n, int step, int r, bool extend, std::vector<QRgb>& tmp) {
      tmp.resize(size_t(n));
      for (int i = 0; i < n; ++i) tmp[size_t(i)] = line[i * step];
      const int span = 2 * r + 1;
      int sum[4] = {0, 0, 0, 0};
      const auto add = [&](int i, int k) {
        if (!extend && (i < 0 || i >= n)) return;
        const QRgb c = tmp[size_t(std::clamp(i, 0, n - 1))];
        sum[0] += k * qAlpha(c); sum[1] += k * qRed(c); sum[2] += k * qGreen(c); sum[3] += k * qBlue(c);
      };
      for (int i = -r; i <= r; ++i) add(i, 1);
      for (int i = 0; i < n; ++i) {
        line[i * step] = qRgba(sum[1] / span, sum[2] / span, sum[3] / span, sum[0] / span);
        add(i + r + 1, 1);
        add(i - r, -1);
      }
    }

    QPainterPath roundBox(const QRectF& r, double radius) {
      QPainterPath path;
      path.addRoundedRect(r, radius, radius);
      return path;
    }

    // A slice's identity as one number: hashed per paint, never formatted (a string per tube per frame showed in profiles).
    size_t layersHash(size_t seed, const QVector<RwShadow>& layers) {
      for (const RwShadow& s : layers) seed = qHashMulti(seed, s.inset, s.blur, s.color.rgba());
      return seed;
    }
    size_t keyOf(const QSize& slice, double radius, const QVector<RwShadow>& layers, qreal dpr) {
      return layersHash(qHashMulti(0, slice.width(), slice.height(), radius, dpr), layers);
    }

    // The slice: the box `slice` (logical) at `pad` in, every layer blurred and accumulated, at `dpr`.
    QPixmap renderSlice(const QSize& slice, int pad, double radius, const QVector<RwShadow>& layers, qreal dpr) {
      const QSize full(slice.width() + 2 * pad, slice.height() + 2 * pad);
      QImage out(full * dpr, QImage::Format_ARGB32_Premultiplied);
      out.fill(Qt::transparent);
      const QPainterPath box = roundBox(QRectF(pad, pad, slice.width(), slice.height()), radius);
      QImage layer(out.size(), QImage::Format_ARGB32_Premultiplied);
      for (const RwShadow& s : layers) {
        layer.fill(s.inset ? s.color : QColor(Qt::transparent));
        {
          QPainter lp(&layer);
          lp.setRenderHint(QPainter::Antialiasing);
          lp.scale(dpr, dpr);
          if (s.inset) lp.setCompositionMode(QPainter::CompositionMode_Clear);
          lp.fillPath(box, s.color);
        }
        rwBlur(layer, s.blur / 2 * dpr);
        QPainter lp(&layer);
        lp.setRenderHint(QPainter::Antialiasing);
        lp.scale(dpr, dpr);
        // CSS clips an outer shadow out of its box and an inset one to it: the other side is cleared.
        QPainterPath drop = box;
        if (s.inset) { drop = QPainterPath(); drop.addRect(QRectF(QPointF(0, 0), QSizeF(full))); drop = drop.subtracted(box); }
        lp.setCompositionMode(QPainter::CompositionMode_Clear);
        lp.fillPath(drop, Qt::black);
        lp.end();
        QPainter op(&out);
        op.drawImage(0, 0, layer);
      }
      QPixmap pm = QPixmap::fromImage(out);
      pm.setDevicePixelRatio(dpr);
      return pm;
    }

    // Which of the nine parts are wholly clear (bit r * 3 + c), a pixel round each read too. A frame's middle is the
    // clear inside of its light stretched over the whole box: blending it cost most of a skin's repaint.
    quint16 clearParts(const QPixmap& pm, const qreal sx[4], const qreal sy[4], qreal k) {
      static QHash<size_t, quint16> known;
      const size_t key = qHashMulti(0, pm.cacheKey(), sx[1], sx[2], sx[3], sy[1], sy[2], sy[3]);
      if (const auto it = known.constFind(key); it != known.constEnd()) return *it;
      if (known.size() > 1024) known.clear();
      const QImage img = pm.toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
      quint16 mask = 0;
      for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) {
          const QRect src = QRectF(sx[c] * k, sy[r] * k, (sx[c + 1] - sx[c]) * k, (sy[r + 1] - sy[r]) * k)
                                .toAlignedRect().adjusted(-1, -1, 1, 1) & img.rect();
          bool clear = true;
          for (int y = src.top(); clear && y <= src.bottom(); ++y) {
            const auto* line = reinterpret_cast<const QRgb*>(img.constScanLine(y));
            for (int x = src.left(); clear && x <= src.right(); ++x) clear = qAlpha(line[x]) == 0;
          }
          if (clear) mask |= quint16(1u << (r * 3 + c));
        }
      return *known.insert(key, mask);
    }

    // `pm` over `target` (logical) in nine parts, `m` its logical margins: the corners as drawn, the edges and the
    // middle stretched. The source is cut in device pixels, so a 2x slice lands at its own scale.
    void drawNine(QPainter& p, const QRect& target, const QMargins& m, const QPixmap& pm) {
      const qreal k = pm.devicePixelRatio();
      const int xs[4] = {0, m.left(), target.width() - m.right(), target.width()};
      const int ys[4] = {0, m.top(), target.height() - m.bottom(), target.height()};
      const QSizeF src = QSizeF(pm.size()) / k;
      const qreal sx[4] = {0, qreal(m.left()), src.width() - m.right(), src.width()};
      const qreal sy[4] = {0, qreal(m.top()), src.height() - m.bottom(), src.height()};
      const quint16 clear = clearParts(pm, sx, sy, k);
      for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) {
          if (clear & (1u << (r * 3 + c))) continue;   // over SourceOver a clear part paints nothing
          const QRectF to(target.x() + xs[c], target.y() + ys[r], xs[c + 1] - xs[c], ys[r + 1] - ys[r]);
          const QRectF from(sx[c] * k, sy[r] * k, (sx[c + 1] - sx[c]) * k, (sy[r + 1] - sy[r]) * k);
          if (to.width() > 0 && to.height() > 0 && from.width() > 0 && from.height() > 0) p.drawPixmap(to, pm, from);
        }
    }

    gui::LruCache<size_t, QPixmap>& slices() {
      static gui::LruCache<size_t, QPixmap> cache(160);
      return cache;
    }
  }  // namespace

  void rwBoxBlur(QImage& img, int r, bool extend) {
    if (r < 1 || img.isNull()) return;
    if (img.format() != QImage::Format_ARGB32_Premultiplied) img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int w = img.width(), h = img.height(), stride = int(img.bytesPerLine() / 4);
    auto* px = reinterpret_cast<QRgb*>(img.bits());
    std::vector<QRgb> tmp;
    for (int pass = 0; pass < 3; ++pass) {
      for (int y = 0; y < h; ++y) boxLine(px + y * stride, w, 1, r, extend, tmp);
      for (int x = 0; x < w; ++x) boxLine(px + x, h, stride, r, extend, tmp);
    }
  }

  void rwBlur(QImage& img, double sigma, bool extend) {
    if (sigma < 0.5) return;
    rwBoxBlur(img, std::max(1, int(std::lround(std::sqrt(sigma * sigma + 0.25) - 0.5))), extend);
  }

  void paintShadows(QPainter& p, const QRect& box, double radius, const QVector<RwShadow>& layers) {
    if (layers.isEmpty() || box.width() < 2 || box.height() < 2) return;
    int pad = 0, inner = 0;
    for (const RwShadow& s : layers) (s.inset ? inner : pad) = std::max(s.inset ? inner : pad, rwReach(s.blur));
    pad = std::max(pad, inner);   // an inset light is the colour outside the box blurred in: it needs that outside
    // The corner and the light's reach either side of the edge, both sides, and the one pixel stretched between: a
    // narrower box would blur as a short one does, its light fainter than a long edge's.
    const int side = 2 * (int(std::ceil(radius)) + std::max(inner, pad)) + 1;
    const QSize slice(std::min(box.width(), side), std::min(box.height(), side));
    const qreal dpr = std::max<qreal>(1, p.device() ? p.device()->devicePixelRatio() : 1);
    const size_t id = keyOf(slice, radius, layers, dpr);
    const QPixmap* pm = slices().find(id);
    if (!pm) pm = &slices().insert(id, renderSlice(slice, pad, radius, layers, dpr));
    const auto margin = [pad](int boxSide, int sliceSide, bool lead) {
      const int half = sliceSide / 2;
      return pad + (lead ? half : sliceSide - half - (boxSide > sliceSide ? 1 : 0));
    };
    const QMargins m(margin(box.width(), slice.width(), true), margin(box.height(), slice.height(), true),
                     margin(box.width(), slice.width(), false), margin(box.height(), slice.height(), false));
    drawNine(p, box.adjusted(-pad, -pad, pad, pad), m, *pm);
  }

  bool hasTextGlow(const QWidget* w) {
    const auto* label = qobject_cast<const QLabel*>(w);
    if (!label || label->text().isEmpty() || label->textFormat() == Qt::RichText) return false;
    const QString n = label->objectName();
    return n == QLatin1String("modalTitle") || n == QLatin1String("chatHeaderTitle") || n == QLatin1String("sectionLabel") ||
           n == QLatin1String("tlSectionTitle") ||
           n == QLatin1String("modalSection") || n == QLatin1String("statusHint");
  }

  // windows.css titles (4px and 14px of the neon; by day a 1px edge and 6px at 35%), tiles.css section labels (2px at
  // 80% and 10px at 85% of how lit, in their own colour if any, none by day), --rw-text-glow (6px of the haze).
  void paintTextGlow(QPainter& p, const QWidget* w, const QPoint& at, const RetrowaveTokens& t, double on) {
    const auto* label = qobject_cast<const QLabel*>(w);
    if (!label) return;
    const QString n = label->objectName();
    const double k = rwGlowK(t, on);
    QVector<RwShadow> layers;
    if (n == QLatin1String("modalTitle") || n == QLatin1String("chatHeaderTitle"))   // windows.css .chat-title-text too
      layers = t.glowBase < 1 ? QVector<RwShadow>{{1, t.a}, {6, rwAlpha(t.a, 0.35)}} : QVector<RwShadow>{{4, rwAlpha(t.a, on)}, {14 * k, rwAlpha(t.a, on)}};
    else if ((n == QLatin1String("sectionLabel") || n == QLatin1String("tlSectionTitle")) && t.glowBase >= 1) {
      const QColor own(label->property("sectionColor").toString()), lit = own.isValid() ? own : t.a;
      layers = {{2, rwAlpha(lit, std::min(1.0, 0.8 * on))}, {10 * k, rwAlpha(lit, std::min(1.0, 0.85 * on))}};
    } else if (n == QLatin1String("modalSection") || n == QLatin1String("statusHint")) layers = {{6, t.haze}};   // --rw-text-glow
    if (layers.isEmpty()) return;
    const qreal dpr = std::max<qreal>(1, p.device() ? p.device()->devicePixelRatio() : 1);
    int pad = 0;
    for (const RwShadow& s : layers) pad = std::max(pad, rwReach(s.blur));
    const QRect text = label->contentsRect().adjusted(std::max(0, label->indent()), 0, 0, 0).translated(pad, pad);
    const int flags = int(label->alignment()) | (label->wordWrap() ? int(Qt::TextWordWrap) : 0);
    const size_t key = qHashMulti(1, label->text(), label->font(), int(label->alignment()), label->wordWrap(), label->indent());
    const auto ink = [&](QPainter& lp, const QColor& c) { lp.setFont(label->font()); lp.setPen(c); lp.drawText(text, flags, label->text()); };
    p.drawPixmap(at - QPoint(pad, pad), rwInkGlow(key, label->size(), pad, dpr, layers, ink));
  }

  QPixmap rwInkGlow(size_t key, const QSize& size, int pad, qreal dpr, const QVector<RwShadow>& layers,
                    const std::function<void(QPainter&, const QColor&)>& ink, bool extend) {
    const size_t id = layersHash(qHashMulti(key, size.width(), size.height(), pad, dpr, extend), layers);
    if (const QPixmap* pm = slices().find(id)) return *pm;
    QImage out((size + QSize(2 * pad, 2 * pad)) * dpr, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    for (const RwShadow& s : layers) {
      QImage layer(out.size(), QImage::Format_ARGB32_Premultiplied);
      layer.fill(Qt::transparent);
      QPainter lp(&layer);
      lp.scale(dpr, dpr);
      ink(lp, s.color);
      lp.end();
      rwBlur(layer, s.blur / 2 * dpr, extend);
      QPainter(&out).drawImage(0, 0, layer);
    }
    out.setDevicePixelRatio(dpr);
    return slices().insert(id, QPixmap::fromImage(out));
  }

  int rwShadowCacheSize() { return slices().size(); }

}  // namespace stencil::support
