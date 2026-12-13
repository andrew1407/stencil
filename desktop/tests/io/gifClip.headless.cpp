// A GIF read as a clip (llm-chat.md §14.6, io/clip/gifFrames): the timeline read off its blocks, frames counted at
// 30 a second over its delays, a frame decoded by index, and io/MediaLoader opening one as a video when asked.
// Browser twin: browser-extension/src/popup/assistant/pictures/clipTimeline.js.
#include "MediaLoader.hpp"
#include "gifFrames.hpp"

#include <QDir>
#include <QFile>
#include <QImage>

#include "../support/check.hpp"
#include "../support/media/animatedGif.hpp"
#include "mediaLoaderDrive.hpp"

namespace clip = stencil::gui::clip;

void checkGifClip(const QString& dir) {
  check(clip::lastFrameOf(600) == 17 && clip::lastFrameOf(0) == 0, "a 600 ms timeline ends on frame 17");
  check(clip::frameOfMs(400, 17) == 12 && clip::frameOfMs(9000, 17) == 17, "a time names its frame, clamped");
  check(clip::msOfFrame(12) == 400, "a frame names its time");
  check(clip::gifDelayMs(0) == 100 && clip::gifDelayMs(10) == 100 && clip::gifDelayMs(20) == 20,
        "a delay of 10 ms or less plays at 100 ms, as browsers play it");

  const QVector<QColor> table{Qt::red, Qt::green, Qt::blue, Qt::white};
  const QByteArray gif = stencil::testsupport::animatedGif(QSize(8, 6), table, {10, 20, 30});
  const clip::GifTimeline line = clip::gifTimeline(gif);
  check(line.delaysMs == QVector<int>({100, 200, 300}) && line.totalMs == 600, "the delays are read off the blocks");
  check(line.frameAt(0) == 0 && line.frameAt(133) == 1 && line.frameAt(400) == 2 && line.frameAt(700) == 1,
        "the frame on show at a time, looping");
  check(clip::gifTimeline("not a gif at all").frames() == 0, "anything else has no timeline");
  // The blocks come off the web: every cut of the stream reads, its frame count growing with the bytes and
  // never past the whole file's.
  int seen = 0;
  bool grows = true;
  for (qsizetype n = 0; n <= gif.size(); ++n) {
    const int frames = clip::gifTimeline(QByteArrayView(gif).first(n)).frames();
    grows = grows && frames >= seen && frames <= 3;
    seen = frames;
  }
  check(grows && seen == 3, "a GIF cut anywhere reads, its frame count growing with the bytes");
  QByteArray noControl = gif;   // a frame with no graphic control block before it plays at the browsers' 100 ms
  for (qsizetype i = noControl.indexOf("\x21\xf9"); i >= 0; i = noControl.indexOf("\x21\xf9")) noControl.remove(i, 8);
  check(clip::gifTimeline(noControl).delaysMs == QVector<int>({100, 100, 100}), "no control block: the default delay");
  check(clip::gifFrame(gif, 1).pixelColor(3, 3) == QColor(Qt::green), "a frame decodes by its index");

  const QString path = QDir(dir).filePath(QStringLiteral("clip.gif"));
  QFile f(path);
  check(f.open(QIODevice::WriteOnly) && f.write(gif) == gif.size(), "the GIF is on disk");
  f.close();
  stencil::gui::MediaLoader loader;
  QImage got;
  QObject::connect(&loader, &stencil::gui::MediaLoader::loaded, [&got](const QImage& img, const QString&) { got = img; });
  stencil::test::Run run = stencil::test::drive(loader, [&] { loader.load(path, 12); });
  check(run.loads == 1 && !loader.isVideoSource() && got.pixelColor(3, 3) == QColor(Qt::red),
        "off by default, a GIF is a still: its first frame");
  loader.setGifAsVideo(true);
  run = stencil::test::drive(loader, [&] { loader.load(path, 12); });
  check(run.loads == 1 && loader.isVideoSource() && loader.getDurationMs() == 600 && loader.frameRate() == 30,
        "asked, a GIF opens as a video over its delays");
  check(got.pixelColor(3, 3) == QColor(Qt::blue) && run.localPath.isEmpty() && loader.getGifBytes() == gif,
        "frame 12 is 400 ms in: the third GIF frame, a frame with no file of its own");
}
