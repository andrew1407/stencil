#pragma once
// A GIF played as a clip (llm-chat.md §14.6): its bytes, a QMovie (frame-caching while the frames fit) and its
// timeline, each frame standing for its own delay. Shared by the chat's reply clip and the Open Image dialog's scrub.
// Browser twin: browser/js/ui/clip/gifPlayer.js.
#include "gifFrames.hpp"

#include <QByteArray>
#include <QImage>
#include <QObject>

class QBuffer;
class QMovie;
class QTimer;

namespace stencil::gui::clip {

  // RGBA bytes of decoded frames a clip keeps for its jumps back (one 8192 px square): a longer or larger clip
  // keeps none and re-reads from its first frame instead.
  inline constexpr qint64 FRAME_CACHE_BYTES = qint64(256) << 20;

  class GifPlayback : public QObject {
    Q_OBJECT
   public:
    GifPlayback(const QByteArray& gif, QObject* parent, qint64 frameCacheBytes = FRAME_CACHE_BYTES);
    ~GifPlayback() override;
    // The movie reads and the timeline holds at least one frame.
    bool isValid() const;
    const GifTimeline& timeline() const { return line; }
    bool keepsItsFrames() const { return keepsFrames; }
    QByteArray bytes() const;
    QImage currentImage() const;
    // Pause on the frame on screen `ms` into the clip (held inside its last frame); false when it cannot jump.
    bool seekMs(qint64 ms);
    bool jumpTo(int index);
    // Runs from the frame on show, or stops there; a one-frame GIF never steps.
    void setPlaying(bool on);

   signals:
    // A played frame and the ms its frame starts at.
    void stepped(const QImage& image, qint64 startMs);

   private:
    void step();

    QBuffer* buffer;
    QMovie* movie;
    QTimer* timer;
    GifTimeline line;
    int index = 0;
    bool keepsFrames = true;
  };

}  // namespace stencil::gui::clip
