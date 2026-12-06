#include "gifPlayback.hpp"

#include <QBuffer>
#include <QMovie>
#include <QTimer>
#include <algorithm>

namespace stencil::gui::clip {

  namespace {
    constexpr int FALLBACK_DELAY_MS = 100;   // gifDelayMs's floor, for an index past the timeline
  }  // namespace

  GifPlayback::GifPlayback(const QByteArray& gif, QObject* parent)
      : QObject(parent), buffer(new QBuffer(this)), timer(new QTimer(this)), line(gifTimeline(gif)) {
    buffer->setData(gif);
    buffer->open(QIODevice::ReadOnly);
    movie = new QMovie(buffer, "gif", this);
    movie->setCacheMode(QMovie::CacheAll);   // a jump back needs the frames already read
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
    if (!movie->jumpToFrame(to)) return false;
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
