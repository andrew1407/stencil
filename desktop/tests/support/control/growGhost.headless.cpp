// Headless checks for support/control/reveal/modeGhost.hpp playGrowGhost (browser panel/selectionBarMotion.js
// barGrow): under Transition a bar's picture grows from 78% standing on its bottom edge, centred, and lands; no
// other mode plays it. On the minimal platform, where Transition plays (offscreen declines it).
#include "../../../src/support/control/reveal/modeGhost.hpp"
#include "../../../src/support/motionPrefs.hpp"
#include "../../../src/support/uiTimings.hpp"

#include <QApplication>
#include <QElapsedTimer>
#include <QImage>
#include <QList>
#include <QPointer>
#include <QTest>
#include <cstdio>

#include "../check.hpp"

namespace {
  // The box of every pixel of `frame` the red picture shows in, over whatever ground the grab paints.
  QRect paintedBox(const QImage& frame) {
    QRect box;
    for (int y = 0; y < frame.height(); ++y)
      for (int x = 0; x < frame.width(); ++x)
        if (const QColor c = frame.pixelColor(x, y); c.red() > c.green() + 40) box |= QRect(x, y, 1, 1);
    return box;
  }
}  // namespace

int main(int argc, char** argv) {
  qputenv("QT_QPA_PLATFORM", "minimal");
  qunsetenv("STENCIL_NO_ANIM");
  QApplication app(argc, argv);
  using namespace stencil;
  support::setMotionMode(support::MotionMode::TRANSITION);
  QWidget host;
  host.resize(400, 200);
  host.show();
  QPixmap shot(200, 40);
  shot.fill(Qt::red);
  const QRect at(100, 120, 200, 40);
  int landed = 0;
  check(gui::playGrowGhost(&host, shot, at, true, 460, 0.78, support::cubicBezier(0.37, 0, 0.63, 1), [&landed] { ++landed; }),
        "Transition grows the bar");
  QPointer<QWidget> ghost = host.findChild<QWidget*>(QStringLiteral("modeGhost"));
  check(ghost && ghost->geometry() == at, "its picture stands over the bar");
  // Sampled through the flight: every frame stands on the bottom edge, centred, and only grows.
  QList<QRect> boxes;
  QElapsedTimer sampling;
  sampling.start();
  while (ghost && ghost->isVisible() && sampling.elapsed() < 1000) {
    const QRect box = paintedBox(ghost->grab().toImage());
    if (!box.isEmpty()) boxes << box;
    QTest::qWait(15);
  }
  bool grows = boxes.size() > 3, onEdge = grows, centred = grows, seenSmall = false;
  for (int i = 0; i < boxes.size(); ++i) {
    onEdge = onEdge && boxes[i].bottom() == at.height() - 1;
    centred = centred && qAbs((boxes[i].left() + boxes[i].right()) - (at.width() - 1)) <= 2;
    seenSmall = seenSmall || (boxes[i].width() < at.width() * 0.9 && boxes[i].width() >= qFloor(at.width() * 0.78) - 1);
    if (i > 0) grows = grows && boxes[i].width() >= boxes[i - 1].width();
  }
  std::printf("  %lld frames, first %d px wide\n", static_cast<long long>(boxes.size()), boxes.isEmpty() ? 0 : boxes.first().width());
  check(grows && seenSmall, "it grows from 78% to whole");
  check(onEdge, "standing on the bar's bottom edge");
  check(centred, "centred under it");
  QElapsedTimer t;
  t.start();
  while ((landed == 0 || ghost) && t.elapsed() < 1500) QTest::qWait(10);
  check(landed == 1 && !ghost, "it lands once and goes");
  support::setMotionMode(support::MotionMode::SLIDE);
  check(!gui::playGrowGhost(&host, shot, at, false, 180, 0.86, support::cubicBezier(0.4, 0, 1, 1)), "no other mode plays it");
  return failures ? 1 : 0;
}
