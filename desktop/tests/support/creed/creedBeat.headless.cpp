// A section of the creed suite: the sea repaints every other 60 Hz beat, alone or beside other motion on the clock (a
// tooltip, toast, modal or wipe): standing aside for those once froze it to 4 fps behind each (user report).
#include "../../../src/support/vsync/FramePulse.hpp"

#include <QApplication>
#include <QElapsedTimer>
#include <QMainWindow>
#include <cstdio>

#include "../../support/check.hpp"

using stencil::support::FramePulse;

namespace {
  // Counts `of`'s paints, ahead of the skin's filter (the last installed runs first).
  class PaintCount : public QObject {
   public:
    explicit PaintCount(QObject* of) : of(of) { qApp->installEventFilter(this); }
    int paints = 0;

   protected:
    bool eventFilter(QObject* o, QEvent* e) override {
      if (o == of && e->type() == QEvent::Paint) ++paints;
      return false;
    }

   private:
    QObject* of;
  };
}  // namespace

// Under the creed look: a shell's sky, counted over the same stretch of the stepped clock without and with other motion.
void creedSeaKeepsItsBeat(QApplication& app) {
  QMainWindow shell;
  shell.resize(320, 200);
  shell.show();
  PaintCount count(&shell);
  FramePulse::setStepped(true);
  const auto paintsOver = [&](int frames) {
    count.paints = 0;
    const qint64 from = FramePulse::now();
    QElapsedTimer guard;
    guard.start();
    while (FramePulse::now() - from < frames * FramePulse::frameMs() && guard.elapsed() < 5000)
      app.processEvents(QEventLoop::AllEvents, 5);
    return count.paints;
  };
  paintsOver(4);   // the shell's first paints, the sea joining the clock
  const int alone = paintsOver(60);
  int shared = 0;
  {
    QObject other;   // another motion on the clock while it lives
    FramePulse::instance().join(&other, [] { return true; });
    shared = paintsOver(60);
  }
  FramePulse::setStepped(false);
  std::printf("       sea repaints over 60 frames: %d alone, %d beside other motion\n", alone, shared);
  check(alone >= 20 && shared * 10 >= alone * 8, "the sea keeps its beat beside other motion, never held to 4 fps");
}
