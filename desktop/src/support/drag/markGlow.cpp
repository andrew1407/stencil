#include "markGlow.hpp"

#include <QHash>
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

  namespace {
    constexpr double FACE_SHARE = 0.24, CORE_SHARE = 0.35;   // wear.js LIT facePct, corePct
    constexpr double GLOW_NEAR = 2, GLOW_FAR = 6;            // wear.js LIT glowPx
    constexpr int FACE_NEAR = 24;   // a channel step within which a pixel is the face's own colour
    constexpr int RIM_PX = 4;       // px of a control's rim the glyph never reaches

    QColor mixed(const QColor& a, double share, const QColor& b) {
      return QColor::fromRgbF(a.redF() * share + b.redF() * (1 - share), a.greenF() * share + b.greenF() * (1 - share),
                              a.blueF() * share + b.blueF() * (1 - share));
    }
    int apart(QRgb p, const QColor& c) {
      return std::max({std::abs(qRed(p) - c.red()), std::abs(qGreen(p) - c.green()), std::abs(qBlue(p) - c.blue())});
    }
  }  // namespace

  LitGhost lightGhost(const QPixmap& source, const QColor& accent, int pad) {
    const qreal dpr = source.devicePixelRatio() > 0 ? source.devicePixelRatio() : 1.0;
    QImage img = source.toImage().convertToFormat(QImage::Format_ARGB32);
    QHash<QRgb, int> seen;   // the face: the commonest solid colour
    for (int y = 0; y < img.height(); ++y)
      for (const QRgb* p = reinterpret_cast<const QRgb*>(img.constScanLine(y)), *end = p + img.width(); p != end; ++p)
        if (qAlpha(*p) == 255) ++seen[*p];
    QRgb most = 0;
    int mostCount = 0;
    for (auto it = seen.cbegin(); it != seen.cend(); ++it)
      if (it.value() > mostCount) {
        most = it.key();
        mostCount = it.value();
      }
    const QColor face(most), tinted = mixed(accent, FACE_SHARE, face), core = mixed(accent, CORE_SHARE, Qt::white);
    const QRect inner = img.rect().adjusted(qRound(RIM_PX * dpr), qRound(RIM_PX * dpr), -qRound(RIM_PX * dpr), -qRound(RIM_PX * dpr));
    int far = 0;
    for (int y = inner.top(); y <= inner.bottom(); ++y) {
      const auto* row = reinterpret_cast<const QRgb*>(img.constScanLine(y));
      for (int x = inner.left(); x <= inner.right(); ++x)
        if (qAlpha(row[x]) > 0) far = std::max(far, apart(row[x], face));
    }
    QImage glyph(img.size(), QImage::Format_ARGB32);
    glyph.fill(Qt::transparent);
    for (int y = 0; y < img.height(); ++y) {
      auto* row = reinterpret_cast<QRgb*>(img.scanLine(y));
      auto* ink = reinterpret_cast<QRgb*>(glyph.scanLine(y));
      for (int x = 0; x < img.width(); ++x) {
        const int a = qAlpha(row[x]), d = apart(row[x], face);
        if (!a) continue;
        if (d <= FACE_NEAR) row[x] = qRgba(tinted.red(), tinted.green(), tinted.blue(), a);
        else if (far > FACE_NEAR && inner.contains(x, y)) {
          const double t = std::clamp(double(d - FACE_NEAR) / (far - FACE_NEAR), 0.0, 1.0);
          const QColor c = mixed(core, t, tinted);
          row[x] = qRgba(c.red(), c.green(), c.blue(), a);
          ink[x] = qRgba(core.red(), core.green(), core.blue(), int(a * t));
        }
      }
    }
    LitGhost lit;
    lit.face = QPixmap::fromImage(img);
    lit.face.setDevicePixelRatio(dpr);
    if (far <= FACE_NEAR) return lit;
    lit.glyph = QPixmap::fromImage(glyph);
    lit.glyph.setDevicePixelRatio(dpr);
    lit.glowNear = markGlow(lit.glyph, accent, GLOW_NEAR, pad);
    lit.glowFar = markGlow(lit.glyph, accent, GLOW_FAR, pad);
    return lit;
  }

}  // namespace stencil::support
