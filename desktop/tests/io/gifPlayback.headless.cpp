// A GIF played as a clip (io/clip/gifPlayback): every jump and seek lands on its frame whether the decoded frames
// are kept or, for a clip past the frame budget, re-read from the first.
#include "gifPlayback.hpp"

#include <QGuiApplication>

#include "../support/check.hpp"
#include "../support/media/animatedGif.hpp"

namespace clip = stencil::gui::clip;

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);
  const QVector<QColor> table{Qt::red, Qt::green, Qt::blue, Qt::white};
  const QByteArray gif = stencil::testsupport::animatedGif(QSize(8, 6), table, {10, 20, 30});
  const qint64 threeFrames = 8 * 6 * 4 * 3;   // this clip decoded, RGBA
  for (const qint64 budget : {clip::FRAME_CACHE_BYTES, threeFrames, threeFrames - 1}) {
    clip::GifPlayback play(gif, nullptr, budget);
    const auto shows = [&play](const QColor& c) { return play.currentImage().pixelColor(3, 3) == c; };
    check(play.isValid() && play.keepsItsFrames() == (budget >= threeFrames),
          budget >= threeFrames ? "a clip within the budget keeps its frames" : "a clip a byte past the budget keeps none");
    check(play.jumpTo(0) && shows(Qt::red) && play.jumpTo(2) && shows(Qt::blue), "a jump on lands on its frame");
    check(play.jumpTo(1) && shows(Qt::green) && play.jumpTo(1) && shows(Qt::green) && play.jumpTo(0) && shows(Qt::red),
          "a jump back lands on its frame");
    check(play.seekMs(400) && shows(Qt::blue) && play.seekMs(150) && shows(Qt::green), "a seek names its frame by time");
    check(!play.jumpTo(3) && shows(Qt::green), "a frame past the last is no jump");
  }
  std::printf("\n%s (%d failure%s)\n", failures ? "FAILURE" : "SUCCESS", failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
