#pragma once
// A reply clip in its bubble (llm-chat.md §14.6): a GIF through QMovie or a video through QMediaPlayer, paused on its
// first frame until played (muted, looping), with play/pause, the scrub bar and the Frame field kept in step.
// Browser twin: browser/js/ui/chat/row/replyClip.js.
#include "generatedPictures.hpp"
#include "gifPlayback.hpp"

#include <QImage>
#include <QObject>

class QBuffer;
class QMediaPlayer;
class QSlider;
class QSpinBox;
class QTimer;
class QVideoFrame;
class QVideoSink;
class QWidget;

namespace stencil::gui {

  class PlayButton;
  class ReplyPictureView;

  class ReplyClip : public QObject {
    Q_OBJECT
   public:
    // `play`, `scrub` and `frame` are the controls under `view`; the clip stands paused on its first frame.
    ReplyClip(const llm::ReplyPicture& clip, int maxSide, ReplyPictureView* view, PlayButton* play, QSlider* scrub,
              QSpinBox* frame);
    ~ReplyClip() override;
    // The frame on show, a still of the clip's size; null before a video's first frame.
    QImage currentFrame() const;
    int frameIndex() const;
    int lastFrame() const { return last; }
    bool isPlaying() const { return playing; }
    bool isDropped() const { return dropped; }
    // The scrub and field path: pause on frame `n` (clamped to the timeline).
    void showFrame(int n);
    // Runs from the frame on show, or stops there.
    void setPlaying(bool on);

   signals:
    // The clip does not play here, or its frames are past maxSide or maxPixels: dropped at decode (§14.4).
    void unplayable();

   private:
    void startGif(const QByteArray& bytes);
    void showGifFrame(const QImage& img);
    void startVideo(const llm::ReplyPicture& clip);
    void onVideoFrame(const QVideoFrame& f);
    void setBounds(int lastFrame);
    void syncControls(int n);
    void drop();

    ReplyPictureView* view;
    PlayButton* play;
    QSlider* scrub;
    QSpinBox* frame;
    int maxSide;
    int last = 0;
    bool playing = false;
    bool dropped = false;
    clip::GifPlayback* gif = nullptr;
    // video
    QBuffer* bytes = nullptr;
    QMediaPlayer* player = nullptr;
    QVideoSink* sink = nullptr;
    QTimer* settle = nullptr;   // one seek per settled drag, as the Open Image dialog's
    qint64 targetMs = -1;       // a seek's position, until its frame lands
  };

}  // namespace stencil::gui
