#include "box.hpp"

#include "rounded.hpp"
#include "../LruCache.hpp"

#include <QImage>
#include <QPaintDevice>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <vector>

namespace stencil::support {

  namespace {
    // What a kept image is named by: up to seven measures in thousandths, then its colour.
    struct Key {
      std::array<qint64, 8> v{};
      bool operator==(const Key& o) const { return v == o.v; }
    };
    Key keyOf(std::initializer_list<double> measures, QRgb color = 0) {
      Key k;
      size_t i = 0;
      for (const double m : measures) k.v[i++] = std::llround(m * 1000);
      k.v[7] = color;
      return k;
    }
    size_t qHash(const Key& k, size_t seed = 0) { return qHashBits(k.v.data(), sizeof k.v, seed); }

    // One axis of the image: the run in the middle where its pixels' alpha factors stay flat.
    struct Axis { int from = 0, to = 0; };

    // A flat run is stretched from one pixel: within half a level of alpha of the peak it draws the same.
    Axis axisOf(std::vector<double>& f, int px, double scale, double reach, double extent, double blur, double alpha) {
      f.resize(size_t(px));
      for (int i = 0; i < px; ++i) f[size_t(i)] = cssShadowProfile((i + 0.5) / scale - reach, extent, blur);
      const auto top = std::max_element(f.begin(), f.end());
      const double peak = *top;
      const auto flat = [&](int i) { return (peak - f[size_t(i)]) * alpha * 255 < 0.5; };
      Axis a;
      a.from = a.to = int(top - f.begin());
      while (a.from > 0 && flat(a.from - 1)) --a.from;
      while (a.to < px - 1 && flat(a.to + 1)) ++a.to;
      return a;
    }

    struct Slices { QImage image; Axis x, y; int w = 0, h = 0; };

    Slices slicesOf(const QSizeF& grown, double reach, double blur, const QColor& c, double scale) {
      Slices s;
      s.w = int(std::ceil((grown.width() + 2 * reach) * scale));
      s.h = int(std::ceil((grown.height() + 2 * reach) * scale));
      std::vector<double> fx, fy;
      s.x = axisOf(fx, s.w, scale, reach, grown.width(), blur, c.alphaF());
      s.y = axisOf(fy, s.h, scale, reach, grown.height(), blur, c.alphaF());
      const int cw = s.w - (s.x.to - s.x.from), ch = s.h - (s.y.to - s.y.from);
      s.image = QImage(cw, ch, QImage::Format_ARGB32_Premultiplied);
      const auto src = [](const Axis& a, int i) { return i < a.from ? i : i + (a.to - a.from); };
      for (int j = 0; j < ch; ++j) {
        auto* row = reinterpret_cast<QRgb*>(s.image.scanLine(j));
        const double k = c.alphaF() * 255 * fy[size_t(src(s.y, j))];
        for (int i = 0; i < cw; ++i) row[i] = qPremultiply(qRgba(c.red(), c.green(), c.blue(), int(std::lround(k * fx[size_t(src(s.x, i))]))));
      }
      return s;
    }

    // A rounded box: its shadow over the flat middle cut to what the corners and the blur's reach need (rounded.hpp),
    // and the one middle column and row stretched over the rest, as the square's slices are.
    Slices roundedSlicesOf(const QSizeF& grown, double radius, double reach, double blur, const QColor& c, double scale) {
      const double cw = std::min(grown.width(), 2 * radius + 4 * reach + 2), chL = std::min(grown.height(), 2 * radius + 4 * reach + 2);
      const int w = int(std::ceil((cw + 2 * reach) * scale)), h = int(std::ceil((chL + 2 * reach) * scale));
      std::vector<float> a(size_t(w) * size_t(h));
      if (blur > 0) {   // kept by shape alone: a new colour (a face swap) only re-tints it
        static gui::LruCache<Key, std::vector<float>> shapes(8);
        const Key shape = keyOf({cw, chL, radius, blur, scale});
        const std::vector<float>* kept = shapes.find(shape);
        a = kept ? *kept : shapes.insert(shape, roundedShadowAlpha(w, h, cw * scale, chL * scale, radius * scale, reach * scale, blur / 2 * scale));
      } else {   // no blur: the body's own antialiased coverage
        QImage mask(w, h, QImage::Format_ARGB32_Premultiplied);
        mask.fill(Qt::transparent);
        QPainter q(&mask);
        q.setRenderHint(QPainter::Antialiasing);
        q.scale(scale, scale);
        QPainterPath body;
        body.addRoundedRect(QRectF(reach, reach, cw, chL), radius, radius);
        q.fillPath(body, Qt::white);
        q.end();
        for (int y = 0; y < h; ++y) {
          const auto* row = reinterpret_cast<const QRgb*>(mask.constScanLine(y));
          for (int x = 0; x < w; ++x) a[size_t(y * w + x)] = qAlpha(row[x]) / 255.0f;
        }
      }
      Slices s;
      s.image = QImage(w, h, QImage::Format_ARGB32_Premultiplied);
      for (int y = 0; y < h; ++y) {
        auto* row = reinterpret_cast<QRgb*>(s.image.scanLine(y));
        for (int x = 0; x < w; ++x)
          row[x] = qPremultiply(qRgba(c.red(), c.green(), c.blue(), int(std::lround(c.alphaF() * 255 * std::clamp(a[size_t(y * w + x)], 0.0f, 1.0f)))));
      }
      s.w = int(std::ceil((grown.width() + 2 * reach) * scale));
      s.h = int(std::ceil((grown.height() + 2 * reach) * scale));
      s.x.from = w / 2, s.x.to = s.w - (w - w / 2 - 1) - 1;
      s.y.from = h / 2, s.y.to = s.h - (h - h / 2 - 1) - 1;
      return s;
    }

    gui::LruCache<Key, Slices>& cache() {
      static gui::LruCache<Key, Slices> kept(32);
      return kept;
    }
  }  // namespace

  double cssShadowProfile(double x, double extent, double blur) {
    if (blur <= 0) return x >= 0 && x < extent ? 1 : 0;
    const double k = 1 / (blur / 2 * std::sqrt(2.0));
    return 0.5 * (std::erf(x * k) - std::erf((x - extent) * k));
  }

  int cssShadowCacheSize() { return cache().size(); }

  double cssSpreadRadius(double radius, double spread) {
    if (radius <= 0) return 0;
    if (spread <= 0 || radius >= spread) return std::max(0.0, radius + spread);
    const double r = radius / spread - 1;   // css-backgrounds: a corner sharper than the spread keeps some of its edge
    return radius + spread * (1 + r * r * r);
  }

  void paintCssShadow(QPainter& p, const QRectF& box, const CssShadow& s) {
    const QRectF grown = box.adjusted(-s.spread, -s.spread, s.spread, s.spread).translated(s.at);
    if (s.color.alpha() == 0 || grown.width() <= 0 || grown.height() <= 0) return;
    const qreal dpr = p.device() ? p.device()->devicePixelRatioF() : 1;
    const double scale = dpr * std::max(1e-3, std::hypot(p.transform().m11(), p.transform().m12()));
    const double reach = s.blur > 0 ? s.blur * 1.5 + 1 : 0;
    const double radius = std::min(cssSpreadRadius(s.radius, s.spread), std::min(grown.width(), grown.height()) / 2);
    const double flat = 2 * radius + 4 * reach + 2;
    const QSizeF cut = radius > 0 ? QSizeF(std::min(grown.width(), flat), std::min(grown.height(), flat)) : grown.size();
    const Key key = keyOf({cut.width(), cut.height(), s.blur, scale, radius, radius > 0 ? grown.width() : 0,
                           radius > 0 ? grown.height() : 0}, s.color.rgba());
    const Slices* kept = cache().find(key);
    if (!kept) kept = &cache().insert(key, radius > 0 ? roundedSlicesOf(grown.size(), radius, reach, s.blur, s.color, scale)
                                                      : slicesOf(grown.size(), reach, s.blur, s.color, scale));
    const Slices& slices = *kept;   // stands until the next insert: none below
    const QPointF o = grown.topLeft() - QPointF(reach, reach);
    p.save();
    QPainterPath outside;
    outside.setFillRule(Qt::OddEvenFill);
    outside.addRect(QRectF(o, QSizeF(slices.w / scale, slices.h / scale)).united(box));
    outside.addRoundedRect(box, s.radius, s.radius);
    p.setClipPath(outside, Qt::IntersectClip);
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    using Run = std::pair<int, int>;   // a band's pixels on the device, and the image's it is drawn from
    const auto bands = [](const Axis& a, int px) {
      const int flat = a.to - a.from;
      return std::array<std::pair<Run, Run>, 3>{{{{0, a.from}, {0, a.from}}, {{a.from, a.to + 1}, {a.from, a.from + 1}},
                                                 {{a.to + 1, px}, {a.from + 1, px - flat}}}};
    };
    for (const auto& [dy, sy] : bands(slices.y, slices.h))
      for (const auto& [dx, sx] : bands(slices.x, slices.w)) {
        if (dx.second <= dx.first || dy.second <= dy.first) continue;
        const QRectF target(o.x() + dx.first / scale, o.y() + dy.first / scale, (dx.second - dx.first) / scale, (dy.second - dy.first) / scale);
        p.drawImage(target, slices.image, QRectF(sx.first, sy.first, sx.second - sx.first, sy.second - sy.first));
      }
    p.restore();
  }

}  // namespace stencil::support
