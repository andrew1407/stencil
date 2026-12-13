#include "gifPlayback.hpp"

#include <QBuffer>
#include <QImageReader>
#include <QMovie>
#include <QTimer>
#include <algorithm>

namespace stencil::gui::clip {

  namespace {
    constexpr int FALLBACK_DELAY_MS = 100;   // gifDelayMs's floor, for an index past the timeline
  }  // namespace

  GifPlayback::GifPlayback(const QByteArray& gif, QObject* parent, qint64 frameCacheBytes)
      : QObject(parent), buffer(new QBuffer(this)), timer(new QTimer(this)), line(gifTimeline(gif)) {
    buffer->setData(gif);
    buffer->open(QIODevice::ReadOnly);
    // Every frame decodes to the whole canvas, 4 bytes a pixel.
    const QSize canvas = QImageReader(buffer, "gif").size();
    buffer->seek(0);
    movie = new QMovie(buffer, "gif", this);
    keepsFrames = qint64(line.frames()) * canvas.width() * canvas.height() * 4 <= frameCacheBytes;
    movie->setCacheMode(keepsFrames ? QMovie::CacheAll : QMovie::CacheNone);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this, [this] { step(); });
  }

  GifPlayback::~GifPlayback() {
    timer->stop();
    delete movie;   // before the buffer it reads
  }

  bool GifPlayback::isValid() const { return movie->isValid() && line.frames() > 0; }

  QByteArray GifPlayback::bytes() const { return buffer->data(); }

  QImage GifPlayback::currentImage() const { return movie->currentImage(); }

  bool GifPlayback::jumpTo(int to) {
    if (keepsFrames) {
      if (!movie->jumpToFrame(to)) return false;
    } else {
      // Unkept, a movie only steps on or rewinds (past its last frame, to the first): an earlier frame is read again.
      if (to < 0 || to >= line.frames()) return false;
      if (to < movie->currentFrameNumber() && !movie->jumpToFrame(0)) return false;
      for (int at = movie->currentFrameNumber(); at < to; at = movie->currentFrameNumber())
        if (!movie->jumpToNextFrame() || movie->currentFrameNumber() <= at) return false;
    }
    index = to;
    return true;
  }

  bool GifPlayback::seekMs(qint64 ms) {
    timer->stop();
    return jumpTo(line.frameAt(std::min(ms, std::max<qint64>(0, line.totalMs - 1))));
  }

  void GifPlayback::setPlaying(bool on) {
    if (!on) return timer->stop();
    if (line.frames() > 1) timer->start(line.delaysMs.value(index, FALLBACK_DELAY_MS));
  }

  void GifPlayback::step() {
    if (line.frames() == 0) return;
    if (jumpTo((index + 1) % line.frames())) emit stepped(movie->currentImage(), line.startsMs.value(index));
    timer->start(line.delaysMs.value(index, FALLBACK_DELAY_MS));
  }

}  // namespace stencil::gui::clip
