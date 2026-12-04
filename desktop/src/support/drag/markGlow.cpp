#include "markGlow.hpp"

#include <QImage>
#include <algorithm>
#include <vector>

namespace stencil::support {

  namespace {
    // One pass of a box blur over a `w` x `h` alpha plane, along x or y; three make a near-gaussian.
    void boxBlurAlpha(std::vector<int>& a, int w, int h, int r, bool horizontal) {
      const int lines = horizontal ? h : w, len = horizontal ? w : h, step = horizontal ? 1 : w;
      std::vector<int> line(len);
      for (int l = 0; l < lines; ++l) {
        int* at = a.data() + (horizontal ? l * w : l);
        for (int i = 0; i < len; ++i) line[i] = at[i * step];
        int sum = 0;
        for (int i = -r; i <= r; ++i) sum += line[std::clamp(i, 0, len - 1)];
        for (int i = 0; i < len; ++i) {
          at[i * step] = sum / (2 * r + 1);
          sum += line[std::min(i + r + 1, len - 1)] - line[std::max(i - r, 0)];
        }
      }
    }
  }  // namespace

  // css `drop-shadow(0 0 <blur> <colour>)` of the face's own shape: its alpha, blurred (sigma = blur / 2)
  // and tinted, on a canvas `pad` px wider on every side.
  QPixmap markGlow(const QPixmap& face, const QColor& colour, double blur, int pad) {
    const qreal dpr = face.devicePixelRatio() > 0 ? face.devicePixelRatio() : 1.0;
    const QImage src = face.toImage().convertToFormat(QImage::Format_ARGB32);
    const int p = qRound(pad * dpr), w = src.width() + 2 * p, h = src.height() + 2 * p;
    std::vector<int> a(size_t(w) * h, 0);
    for (int y = 0; y < src.height(); ++y) {
      const auto* row = reinterpret_cast<const QRgb*>(src.constScanLine(y));
      for (int x = 0; x < src.width(); ++x) a[size_t(y + p) * w + x + p] = qAlpha(row[x]);
    }
    const int r = std::max(1, qRound(blur / 2 * dpr));
    for (int pass = 0; pass < 3; ++pass) { boxBlurAlpha(a, w, h, r, true); boxBlurAlpha(a, w, h, r, false); }
    QImage glow(w, h, QImage::Format_ARGB32);
    for (int y = 0; y < h; ++y) {
      auto* row = reinterpret_cast<QRgb*>(glow.scanLine(y));
      for (int x = 0; x < w; ++x) row[x] = qRgba(colour.red(), colour.green(), colour.blue(), a[size_t(y) * w + x]);
    }
    QPixmap out = QPixmap::fromImage(glow);
    out.setDevicePixelRatio(dpr);
    return out;
  }

}  // namespace stencil::support
