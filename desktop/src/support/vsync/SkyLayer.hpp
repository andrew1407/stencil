#pragma once
// A skin's moving sky painted off the GUI thread (creed's sea, playstencil's wave, feelstencil's light): a beat hands
// the whole sky for its moment to one worker, and the grounds repaint once it lands, laying the finished frame. Where
// none fits (a first paint, a resize, a retint, motion off) the ground paints the sky itself, as before.
// No browser twin: a canvas paints on the compositor's own time.
#include <QImage>
#include <QMutex>
#include <QPainter>
#include <QPointer>
#include <QThreadPool>
#include <QWidget>
#include <QtMath>

#include <functional>
#include <utility>

namespace stencil::support {

  class SkyLayer {
   public:
    // Paints the sky over `area` (logical px from the window's corner) for moment `ms`. It runs on the worker, so it
    // may touch only its own copies and its painter's own caches: the GUI thread runs that painter only after settle().
    using Paint = std::function<void(QPainter&, const QRect& area, qint64 ms)>;

    SkyLayer() { pool.setMaxThreadCount(1); }
    ~SkyLayer() { pool.waitForDone(); }
    SkyLayer(const SkyLayer&) = delete;
    SkyLayer& operator=(const SkyLayer&) = delete;

    // The sky for `ms` on a `size` window at `dpr` in the look `key` (a retint is another sky), unless one is in flight.
    void render(QSize size, qreal dpr, quint64 key, qint64 ms, Paint paint) {
      if (busy || size.isEmpty()) return;
      busy = true;
      Frame job = std::exchange(spare, Frame{});
      job.size = size, job.dpr = dpr, job.key = key, job.ms = ms;
      pool.start([this, job = std::move(job), paint = std::move(paint)]() mutable {
        const QSize px(qCeil(job.size.width() * job.dpr), qCeil(job.size.height() * job.dpr));
        if (job.image.size() != px) {   // a sky is opaque: laid, it is a copy
          job.image = QImage(px, QImage::Format_RGB32);
          job.image.fill(Qt::black);
        }
        job.image.setDevicePixelRatio(job.dpr);
        {
          QPainter p(&job.image);
          paint(p, QRect(QPoint(0, 0), job.size), job.ms);
        }
        const QMutexLocker hold(&mutex);
        landed = std::move(job);
      });
    }

    // The landed frame once its moment `due` has come: it becomes the one laid, and its moment is returned; -1 = none
    // yet. One older than `stale` (the sky stood still meanwhile) is dropped, never shown.
    qint64 takeLanded(qint64 due, qint64 stale) {
      const QMutexLocker hold(&mutex);
      if (landed.ms < 0 || landed.ms > due) return -1;
      busy = false;
      if (landed.ms < stale) return spare = std::exchange(landed, Frame{}), -1;
      spare = std::exchange(front, std::exchange(landed, Frame{}));
      return front.ms;
    }

    // Lays `clip` of the kept frame when it is the sky of `area` (window size, at its offset) at `dpr`, in `key`, for
    // `ms`; false = none fits, and the caller paints it.
    bool lay(QPainter& p, const QRect& area, qreal dpr, quint64 key, qint64 ms, const QRect& clip) const {
      if (front.ms != ms || front.key != key || front.size != area.size() || front.dpr != dpr || front.image.isNull()) return false;
      const QRect part = clip & area;
      if (part.isEmpty()) return true;
      const QRectF from(QPointF(part.topLeft() - area.topLeft()) * dpr, QSizeF(part.size()) * dpr);
      p.drawImage(QRectF(part), front.image, from);
      return true;
    }

    // Lays the kept sky over `w`'s paint, else waits out the worker and runs `paintHere`; either way `w`'s window is the
    // one the next beat paints ahead for.
    template <class PaintHere>
    void paintOn(QPainter& p, QWidget* w, const QRect& area, quint64 key, qint64 ms, const QRect& clip, PaintHere&& paintHere) {
      if (!lay(p, area, w->devicePixelRatioF(), key, ms, clip)) {
        settle();
        paintHere();
      }
      window = w->window();
    }

    // False until a ground has painted the sky: a beat then has no window to paint ahead for.
    bool hasWindow() const { return !window.isNull(); }

    // The sky for `ms` at the size and ratio of the window it last painted on (render()), unless none yet.
    void renderAhead(quint64 key, qint64 ms, Paint paint) {
      if (window) render(window->size(), window->devicePixelRatioF(), key, ms, std::move(paint));
    }

    // Waits out a render in flight, its frame left for the beat to take: the painter is then the GUI thread's to run.
    void settle() { pool.waitForDone(); }

   private:
    struct Frame {
      QImage image;
      QSize size;
      qreal dpr = 1;
      quint64 key = 0;
      qint64 ms = -1;
    };
    QThreadPool pool;   // its own one thread: the global pool also runs the raster engine's threaded spans
    QMutex mutex;       // guards `landed`, the one slot the worker writes
    Frame front, spare, landed;
    bool busy = false;  // a render is in flight or landed untaken (GUI thread only)
    QPointer<QWidget> window;   // the window the sky last painted on (GUI thread only)
  };

}  // namespace stencil::support
