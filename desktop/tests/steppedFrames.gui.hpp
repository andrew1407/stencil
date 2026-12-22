#pragma once
// A GUI case's motion on the frame clock's own beats: each FramePulse beat moves every motion one frame
// (FramePulse::setStepped), Qt's animations ride the pulse through AnimationDriver, and `eachFrame` samples once
// a beat, so a loaded machine slows a motion down and never makes its steps coarser. No browser twin.
#include "../src/support/vsync/AnimationDriver.hpp"

#include <QtCore/qtestsupport_core.h>
#include <functional>
#include <memory>

namespace stencil::guitest {

  class SteppedFrames {
   public:
    SteppedFrames() : driver(new support::AnimationDriver(QCoreApplication::instance())) {
      support::FramePulse::setStepped(true);
      driver->install();
    }
    ~SteppedFrames() {
      driver->uninstall();
      delete driver;
      support::FramePulse::setStepped(false);
    }
    SteppedFrames(const SteppedFrames&) = delete;
    SteppedFrames& operator=(const SteppedFrames&) = delete;

    // `sample` runs last in every beat, after each motion's step, for as long as the returned owner lives.
    static std::unique_ptr<QObject> eachFrame(std::function<void()> sample) {
      auto owner = std::make_unique<QObject>();
      support::FramePulse::instance().join(owner.get(), [sample = std::move(sample)] {
        sample();
        return true;
      }, support::FramePulse::LATE);
      return owner;
    }

    // Turns the loop until `ms` of the motions' own clock have passed (none at ms <= 0), the frames kept coming;
    // `capMs` of wall time only turns a hang into a false.
    static bool waitMs(qint64 ms, int capMs = 20000) {
      const qint64 from = support::FramePulse::now();
      const auto beat = eachFrame([] {});
      return QTest::qWaitFor([from, ms] { return support::FramePulse::now() - from >= ms; }, capMs);
    }

   private:
    support::AnimationDriver* driver;
  };

}  // namespace stencil::guitest
