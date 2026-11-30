#pragma once
// Times a window's paints while a motion runs; two in a row past half a frame put the pulse on half rate for the
// rest of that motion, never below 60 Hz: a full-window raster at 120 Hz dropped frames unevenly, and a held 30 Hz
// on a 60 Hz screen read as lag beside the browser (user reports). No browser twin: the compositor paces a page.
#include "FramePulse.hpp"

#include <QElapsedTimer>
#include <QEvent>
#include <QWidget>

namespace stencil::support {

  class PaintCost : public QObject {
   public:
    // Lives as long as `motion`; `window` is the top-level whose paints are timed.
    PaintCost(QWidget* window, QObject* motion) : QObject(motion), motion(motion) {
      if (window) window->installEventFilter(this);
    }
    // Half of the display's rate still meets 60 Hz (ms per frame: 8 at 120 Hz).
    static bool canHalve() { return 2 * FramePulse::frameMs() <= 17; }

   protected:
    bool eventFilter(QObject* o, QEvent* e) override {
      if (e->type() != QEvent::UpdateRequest || held || !canHalve()) return false;
      QElapsedTimer clock;
      clock.start();
      o->event(e);
      over = clock.nsecsElapsed() * 2 > qint64(FramePulse::frameMs()) * 1000000 ? over + 1 : 0;
      if (over >= 2) {
        held = true;
        FramePulse::instance().holdHalfRate(motion);
      }
      return true;
    }

   private:
    QObject* motion;
    int over = 0;
    bool held = false;
  };

}  // namespace stencil::support
