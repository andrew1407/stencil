#include "gifFrames.hpp"
#include "MediaLoader.hpp"   // capReader

#include <QBuffer>
#include <QImageReader>
#include <algorithm>
#include <cmath>

namespace stencil::gui::clip {

  namespace {
    // A GIF colour table follows its descriptor when the packed byte's top bit is set: 3 bytes × 2^(n+1).
    qsizetype colorTable(quint8 packed) { return (packed & 0x80) ? 3 * (qsizetype(1) << ((packed & 7) + 1)) : 0; }

    // Skips a run of data sub-blocks (each a length byte, then that many bytes; 0 ends it); -1 past the end.
    qsizetype skipBlocks(QByteArrayView b, qsizetype p) {
      while (p < b.size()) {
        const quint8 n = quint8(b[p++]);
        if (n == 0) return p;
        p += n;
      }
      return -1;
    }
  }  // namespace

  int lastFrameOf(qint64 ms) { return ms > 0 ? std::max(0, int(std::lround(ms * FPS / 1000.0)) - 1) : 0; }

  int frameOfMs(qint64 ms, int last) { return std::clamp(int(std::lround(ms * FPS / 1000.0)), 0, std::max(0, last)); }

  qint64 msOfFrame(int frame) { return std::llround(std::max(0, frame) * 1000.0 / FPS); }

  int gifDelayMs(int rawMs) { return rawMs > 10 ? rawMs : 100; }

  int GifTimeline::frameAt(qint64 ms) const {
    if (startsMs.isEmpty()) return 0;
    const qint64 t = totalMs > 0 ? ((ms % totalMs) + totalMs) % totalMs : 0;
    const auto it = std::upper_bound(startsMs.cbegin(), startsMs.cend(), t);
    return std::max(0, int(it - startsMs.cbegin()) - 1);
  }

  bool isGif(QByteArrayView head) {
    return head.size() >= 6 && head.first(4) == QByteArrayView("GIF8") && (head[4] == '7' || head[4] == '9') &&
           head[5] == 'a';
  }

  GifTimeline gifTimeline(QByteArrayView b) {
    GifTimeline t;
    if (!isGif(b) || b.size() < 13) return t;
    qsizetype p = 13 + colorTable(quint8(b[10]));
    int pending = 0;
    while (p > 0 && p < b.size()) {
      const quint8 kind = quint8(b[p++]);
      if (kind == 0x21 && p < b.size()) {
        const quint8 label = quint8(b[p++]);
        // The graphic control block: its size byte (4), packed flags, then the delay in hundredths, little-endian.
        if (label == 0xf9 && p + 4 < b.size()) pending = (quint8(b[p + 2]) | (quint8(b[p + 3]) << 8)) * 10;
        p = skipBlocks(b, p);
      } else if (kind == 0x2c && p + 9 < b.size()) {
        p = skipBlocks(b, p + 9 + colorTable(quint8(b[p + 8])) + 1);
        t.delaysMs << gifDelayMs(pending);
        pending = 0;
      } else {
        break;   // the trailer, or a stream that ends early
      }
    }
    for (const int d : t.delaysMs) {
      t.startsMs << t.totalMs;
      t.totalMs += d;
    }
    return t;
  }

  QImage gifFrame(const QByteArray& bytes, int index) {
    QByteArray copy = bytes;
    QBuffer buf(&copy);
    buf.open(QIODevice::ReadOnly);
    QImageReader reader(&buf, "gif");
    if (!capReader(reader)) return QImage();
    QImage img;
    for (int i = 0; i <= std::max(0, index); ++i) {
      QImage next = reader.read();
      if (next.isNull()) return i == 0 ? QImage() : img;
      img = std::move(next);
    }
    return img;
  }

}  // namespace stencil::gui::clip
