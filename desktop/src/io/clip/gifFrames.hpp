#pragma once
// A clip's frame arithmetic (llm-chat.md §14.6) and a GIF read as a clip: the Frame field counts at the Open Image
// dialog's fixed 30 a second over the clip's timeline, a GIF's timeline being its frame delays added up.
// Browser twin: browser-extension/src/popup/assistant/pictures/clipTimeline.js.
#include <QByteArray>
#include <QByteArrayView>
#include <QImage>
#include <QVector>

namespace stencil::gui::clip {

  // Browser FRAME_INDEX_FPS: a video's true rate is not readable everywhere, so frames count at this.
  inline constexpr int FPS = 30;

  // The last frame a `ms`-long timeline holds; 0 for an empty or unknown one.
  int lastFrameOf(qint64 ms);
  int frameOfMs(qint64 ms, int last);
  qint64 msOfFrame(int frame);

  // Browsers play a GIF delay of 10 ms or less at 100 ms, so the timeline counts it that way too.
  int gifDelayMs(int rawMs);

  struct GifTimeline {
    QVector<int> delaysMs;   // per frame, already through gifDelayMs
    QVector<qint64> startsMs;
    qint64 totalMs = 0;
    int frames() const { return int(delaysMs.size()); }
    // The GIF frame on screen `ms` into the loop: the last whose start is not past it.
    int frameAt(qint64 ms) const;
  };

  bool isGif(QByteArrayView head);
  // The frames' delays read off the GIF's blocks, no pixel decoded; empty when the stream is not a GIF.
  GifTimeline gifTimeline(QByteArrayView bytes);
  // The GIF frame `index` decoded (every frame before it read in order), held to the decode cap; null when unreadable.
  QImage gifFrame(const QByteArray& bytes, int index);

}  // namespace stencil::gui::clip
