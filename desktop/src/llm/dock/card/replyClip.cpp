#include "replyClip.hpp"
#include "replyImages.hpp"
#include "replyPictureView.hpp"
#include "scrubBar.hpp"

#include <QBuffer>
#include <QMediaPlayer>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QVideoFrame>
#include <QVideoSink>
#include <algorithm>

namespace stencil::gui {

  namespace {
    constexpr int SEEK_SETTLE_MS = 80;    // the Open Image dialog's fetchTimer: one seek per settled drag
    constexpr qint64 SEEK_SLACK_MS = 60;  // a frame streamed before the seek lands is not the target's
    constexpr int LOAD_MS = 8000;         // the bytes are in memory: a player still not loaded by then cannot read them
  }  // namespace

  ReplyClip::ReplyClip(const llm::ReplyPicture& clip, int maxSide, ReplyPictureView* view, PlayButton* play,
                       QSlider* scrub, QSpinBox* frame)
      : QObject(view), view(view), play(play), scrub(scrub), frame(frame), maxSide(maxSide) {
    setObjectName(QStringLiteral("chatReplyClip"));
    connect(play, &QToolButton::clicked, this, [this] { setPlaying(!playing); });
    connect(scrub, &QSlider::valueChanged, this, [this](int n) { showFrame(n); });
    connect(frame, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int n) { showFrame(n); });
    setBounds(0);
    if (clip.mediaType == QLatin1String("image/gif")) startGif(clip.bytes);
    else startVideo(clip);
  }

  ReplyClip::~ReplyClip() {
    // The player reads the buffer, a child too: it goes first.
    if (player) {
      player->stop();
      player->setVideoSink(nullptr);
    }
    delete player;
  }

  QImage ReplyClip::currentFrame() const { return view->getImage(); }

  int ReplyClip::frameIndex() const { return frame->value(); }

  void ReplyClip::setPlaying(bool on) {
    if (dropped || on == playing) return;
    playing = on;
    play->setPlaying(on);
    if (gif) return gif->setPlaying(on);
    if (!player) return;
    targetMs = -1;
    settle->stop();
    if (on) player->play();
    else player->pause();
  }

  void ReplyClip::showFrame(int n) {
    if (dropped) return;
    n = std::clamp(n, 0, last);
    setPlaying(false);
    syncControls(n);
    const qint64 ms = clip::msOfFrame(n);
    if (gif) {
      if (gif->seekMs(ms)) showGifFrame(gif->currentImage());
      return;
    }
    if (!player) return;
    targetMs = ms;
    settle->start();
  }

  void ReplyClip::startGif(const QByteArray& bytes) {
    gif = new clip::GifPlayback(bytes, this);
    if (!gif->isValid()) return drop();
    setBounds(clip::lastFrameOf(gif->timeline().totalMs));
    // The controls follow while it plays.
    connect(gif, &clip::GifPlayback::stepped, this, [this](const QImage& img, qint64 startMs) {
      if (!playing || dropped) return;
      showGifFrame(img);
      syncControls(clip::frameOfMs(startMs, last));
    });
    if (gif->jumpTo(0)) showGifFrame(gif->currentImage());
    syncControls(0);
  }

  void ReplyClip::showGifFrame(const QImage& img) {
    if (llm::pastReplyImageSize(img.width(), img.height(), maxSide, llm::replyImageCaps().maxPixels)) return drop();
    view->setImage(img);
  }

  void ReplyClip::startVideo(const llm::ReplyPicture& clip) {
    bytes = new QBuffer(this);
    bytes->setData(clip.bytes);
    bytes->open(QIODevice::ReadOnly);
    player = new QMediaPlayer(this);   // no audio output: the clip is muted
    sink = new QVideoSink(this);
    player->setVideoSink(sink);
    player->setLoops(QMediaPlayer::Infinite);
    settle = new QTimer(this);
    settle->setSingleShot(true);
    settle->setInterval(SEEK_SETTLE_MS);
    connect(settle, &QTimer::timeout, this, [this] {
      if (!player || targetMs < 0) return;
      player->setPosition(targetMs);
      player->play();   // the sink renders at the new position only while playing; its frame pauses it
    });
    connect(sink, &QVideoSink::videoFrameChanged, this, &ReplyClip::onVideoFrame);
    connect(player, &QMediaPlayer::durationChanged, this, [this](qint64 ms) { setBounds(clip::lastFrameOf(ms)); });
    connect(player, &QMediaPlayer::errorOccurred, this, [this] { drop(); });
    auto* loading = new QTimer(this);
    loading->setSingleShot(true);
    connect(loading, &QTimer::timeout, this, [this] { drop(); });
    loading->start(LOAD_MS);
    connect(player, &QMediaPlayer::mediaStatusChanged, this, [this, loading](QMediaPlayer::MediaStatus s) {
      if (s == QMediaPlayer::InvalidMedia) return drop();
      if (s != QMediaPlayer::LoadedMedia && s != QMediaPlayer::BufferedMedia) return;
      if (!loading->isActive()) return;
      loading->stop();
      targetMs = 0;       // the first frame, rendered once and paused on
      player->play();
    });
    player->setSourceDevice(bytes, QUrl(QStringLiteral("clip.%1").arg(llm::pictureExtension(clip.mediaType))));
  }

  void ReplyClip::onVideoFrame(const QVideoFrame& f) {
    if (dropped || !f.isValid() || !player) return;
    const bool seeking = targetMs >= 0;
    if (seeking && player->position() + SEEK_SLACK_MS < targetMs) return;
    const QSize size = f.size();
    if (llm::pastReplyImageSize(size.width(), size.height(), maxSide, llm::replyImageCaps().maxPixels)) return drop();
    const QImage img = f.toImage();
    if (img.isNull()) return;
    view->setImage(img.copy());
    if (seeking) {
      player->pause();
      targetMs = -1;
    } else if (playing) {
      syncControls(clip::frameOfMs(player->position(), last));
    }
  }

  void ReplyClip::setBounds(int lastFrame) {
    last = std::max(0, lastFrame);
    const QSignalBlocker bs(scrub);
    const QSignalBlocker bf(frame);
    scrub->setRange(0, last);
    frame->setRange(0, last);
  }

  void ReplyClip::syncControls(int n) {
    const QSignalBlocker bs(scrub);
    const QSignalBlocker bf(frame);
    scrub->setValue(n);
    frame->setValue(n);
  }

  void ReplyClip::drop() {
    if (dropped) return;
    dropped = true;
    playing = false;
    if (gif) gif->setPlaying(false);
    if (player) player->stop();
    play->setPlaying(false);
    emit unplayable();
  }

}  // namespace stencil::gui
