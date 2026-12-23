#include "imageTurn.hpp"

#include "imageOps.hpp"   // core/: this file is the seam that may include it

#include <QColorSpace>
#include <QSysInfo>
#include <QThread>
#include <QTransform>

#include <algorithm>
#include <thread>
#include <vector>

namespace stencil::model {

  namespace {
    constexpr int TILT_BAND_MIN_PX = 512 * 512;   // below it a thread costs more than the rows it turns

    // A pixel is four bytes in every depth-32 format, which is all core's kernels assume.
    bool fourBytes(const QImage& img) {
      return img.depth() == 32 && img.bytesPerLine() == img.width() * 4;
    }

    QImage blankLike(const QImage& from, const QSize& size, QImage::Format format) {
      QImage out(size, format);
      out.setDotsPerMeterX(from.dotsPerMeterX());
      out.setDotsPerMeterY(from.dotsPerMeterY());
      out.setColorSpace(from.colorSpace());
      return out;
    }

    QImage blankLike(const QImage& from, const QSize& size) { return blankLike(from, size, from.format()); }

    // Joins every band on the way out, a failed spawn included: a joinable std::thread destroyed terminates.
    struct BandJoin {
      std::vector<std::thread> pool;
      ~BandJoin() {
        for (std::thread& th : pool) th.join();
      }
    };
  }  // namespace

  QSize turnedSize(const QSize& size, int quarters) {
    int w = 0, h = 0;
    core::rotatedDims(size.width(), size.height(), quarters, w, h);
    return {w, h};
  }

  QRect sourceRectOf(const QRect& t, int quarters, const QSize& original) {
    const int w = original.width(), h = original.height();
    switch (core::normalizeQuarters(quarters)) {
      case 1: return QRect(t.y(), h - t.x() - t.width(), t.height(), t.width());
      case 2: return QRect(w - t.x() - t.width(), h - t.y() - t.height(), t.width(), t.height());
      case 3: return QRect(w - t.y() - t.height(), t.x(), t.height(), t.width());
      default: return t;
    }
  }

  QImage turn(const QImage& original, int quarters) {
    const int q = core::normalizeQuarters(quarters);
    if (q == 0 || original.isNull()) return original;
    if (!fourBytes(original)) return original.transformed(QTransform().rotate(q * 90.0));
    QImage out = blankLike(original, turnedSize(original.size(), q));
    core::rotateImageRows(original.constBits(), original.width(), original.height(), q, out.bits(),
                          0, out.height());
    return out;
  }

  QImage mirror(const QImage& original) {
    if (original.isNull()) return original;
    if (!fourBytes(original)) return original.transformed(QTransform().scale(-1, 1));
    QImage out = blankLike(original, original.size());
    core::mirrorImageRows(original.constBits(), original.width(), original.height(), out.bits(), 0,
                          out.height());
    return out;
  }

  QImage turnAndCrop(const QImage& original, int quarters, const QRect& crop) {
    if (original.isNull()) return QImage();
    const int q = core::normalizeQuarters(quarters);
    const QRect clipped = crop.intersected(QRect(QPoint(0, 0), turnedSize(original.size(), q)));
    // QImage::copy(QRect()) is the whole picture, and the canvas always read it that way.
    if (clipped.isNull()) return turn(original, q);
    const QRect src = sourceRectOf(clipped, q, original.size());
    if (!fourBytes(original)) return turn(original.copy(src), q);
    QImage piece = blankLike(original, src.size());
    core::cropImageRows(original.constBits(), original.width(), original.height(), src.x(), src.y(),
                        src.width(), src.height(), piece.bits(), 0, src.height());
    return turn(piece, q);
  }

  // The kernel weighs byte 3 as alpha and the other three alike, so little-endian ARGB32 or RGB32 (B,G,R,A|FF)
  // runs as it stands; anything else goes through RGBA8888. The result is non-premultiplied ARGB32 either way.
  QImage tilt(const QImage& picture, const core::Turn& t) {
    if (picture.isNull() || !core::isTurned(t)) return picture;
    const QImage::Format f = picture.format();
    const bool direct = (f == QImage::Format_ARGB32 || f == QImage::Format_RGB32) && fourBytes(picture) &&
                        QSysInfo::ByteOrder == QSysInfo::LittleEndian;
    const QImage src = direct ? picture : picture.convertToFormat(QImage::Format_RGBA8888);
    QImage out = blankLike(src, src.size(), direct ? QImage::Format_ARGB32 : src.format());
    const int w = src.width(), h = src.height();
    // Row bands write disjoint rows, so the threads change no pixel; a small picture stays on one.
    const int bands = w * h < TILT_BAND_MIN_PX ? 1 : std::clamp(QThread::idealThreadCount(), 1, std::max(1, h / 64));
    std::uint8_t* dst = out.bits();
    {
      BandJoin join;
      join.pool.reserve(static_cast<std::size_t>(bands - 1));
      for (int b = 1; b < bands; ++b)
        join.pool.emplace_back(core::turnImageRows, src.constBits(), w, h, std::cref(t), dst, h * b / bands,
                               h * (b + 1) / bands);
      core::turnImageRows(src.constBits(), w, h, t, dst, 0, h / bands);
    }
    return direct ? out : out.convertToFormat(QImage::Format_ARGB32);
  }

  std::optional<double> rotateLineOf(core::Lines& lines, int n, double degrees, const std::optional<core::Point>& at,
                                     QSize size) {
    const std::optional<std::size_t> i = core::lineIndexOf(n, lines.size());
    if (!i) return std::nullopt;
    return core::rotateLineEdit(lines[*i].points, degrees, at, size.width(), size.height());
  }

}  // namespace stencil::model
