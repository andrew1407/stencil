// Headless check of the display-synced frame clock (src/support/vsync/): steps joined to the pulse run in
// the same beat, EARLY before LATE; a finished or orphaned step leaves it and it idles empty; the ticker
// starts, stops and restarts like a QTimer; Qt's animations advance on it once the driver is installed; a
// stepped clock moves one frame a beat; and a half-rate holder spaces the steps two frames apart.
#include "../../../src/support/vsync/AnimationDriver.hpp"
#include "../../../src/support/vsync/FramePulse.hpp"
#include "../../../src/support/vsync/GroundBeat.hpp"

#include <QApplication>
#include <QElapsedTimer>
#include <QThread>
#include <QVariantAnimation>
#include <algorithm>
#include <memory>
#include <vector>

using namespace stencil::support;

#include "../../support/check.hpp"
#include "../pump.hpp"

const stencil::test::Pump pumpUntil{2000, stencil::test::PACE_5MS};

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  FramePulse& pulse = FramePulse::instance();
  check(&pulse == &FramePulse::instance(), "one pulse per app");

  // ── Order and lockstep: a LATE step joined first still runs after an EARLY one, in the same beat.
  QObject ghost, space;
  std::vector<char> seen;
  int lateRuns = 0, earlyRuns = 0;
  pulse.join(&ghost, [&] { seen.push_back('L'); return ++lateRuns < 3; }, FramePulse::LATE);
  pulse.join(&space, [&] { seen.push_back('E'); return ++earlyRuns < 3; });
  pumpUntil([&] { return pulse.size() == 0; });
  check(seen == std::vector<char>({'E', 'L', 'E', 'L', 'E', 'L'}), "each beat steps the space, then the ghost");
  check(pulse.size() == 0, "finished steps leave the pulse");

  // ── An owner gone mid-flight drops its step without running it again.
  auto owner = std::make_unique<QObject>();
  int orphanRuns = 0;
  pulse.join(owner.get(), [&] { ++orphanRuns; return true; });
  pumpUntil([&] { return orphanRuns >= 1; });
  owner.reset();
  const int before = orphanRuns;
  pumpUntil([&] { return pulse.size() == 0; });
  check(orphanRuns == before && pulse.size() == 0, "a destroyed owner's step leaves the pulse");

  // ── A step may join another mid-beat; the newcomer runs from the next beat on.
  QObject a, b;
  int bRuns = 0;
  bool joined = false;
  pulse.join(&a, [&] {
    if (!joined) { joined = true; pulse.join(&b, [&] { return ++bRuns < 2; }); }
    return false;
  });
  pumpUntil([&] { return pulse.size() == 0; });
  check(bRuns == 2, "a step joined from inside a beat runs to its end");

  // ── The ticker: a QTimer's start/stop over the pulse, one step however often it restarts.
  int ticks = 0;
  auto* ticker = new FrameTicker(&app, [&] { ++ticks; });
  ticker->start();
  ticker->stop();
  ticker->start();
  check(ticker->isActive() && pulse.size() == 1, "a restart between beats keeps one step");
  pumpUntil([&] { return ticks >= 3; });
  ticker->stop();
  const int stopped = ticks;
  pumpUntil([&] { return pulse.size() == 0; });
  check(ticks == stopped && pulse.size() == 0, "a stopped ticker leaves the pulse");
  ticker->start();
  pumpUntil([&] { return ticks > stopped; });
  check(ticks > stopped, "a stopped ticker starts again");
  delete ticker;
  pumpUntil([&] { return pulse.size() == 0; });
  check(pulse.size() == 0, "a deleted ticker leaves the pulse");

  // ── Qt's animations on the pulse: they advance, finish, and the driver leaves it once idle.
  AnimationDriver::installForApp();
  AnimationDriver::installForApp();
  QVariantAnimation anim;
  anim.setDuration(80);
  anim.setStartValue(0.0);
  anim.setEndValue(1.0);
  int steps = 0;
  QObject::connect(&anim, &QVariantAnimation::valueChanged, [&] { ++steps; });
  anim.start();   // Qt starts its driver a turn later
  pumpUntil([&] { return pulse.size() == 1 || anim.state() == QAbstractAnimation::Stopped; });
  check(pulse.size() == 1 && anim.state() == QAbstractAnimation::Running, "a running animation puts the driver on the pulse");
  pumpUntil([&] { return anim.state() == QAbstractAnimation::Stopped; });
  check(anim.state() == QAbstractAnimation::Stopped && anim.currentValue().toDouble() == 1.0,
        "an animation driven by the pulse lands on its end value");
  check(steps >= 3, "the animation advanced over several beats");
  pumpUntil([&] { return pulse.size() == 0; });
  check(pulse.size() == 0, "the driver leaves the pulse once no animation runs");

  // ── Stepped (a suite's clock): one frame per beat however late the beats come, and the animations ride it.
  FramePulse::setStepped(true);
  const qint64 from = FramePulse::now();
  QObject stepper;
  int beats = 0;
  qint64 atBeat = -1;
  pulse.join(&stepper, [&] {
    if (++beats == 2) QThread::msleep(120);   // a stall worth seven frames
    atBeat = FramePulse::now();
    return beats < 4;
  });
  pumpUntil([&] { return pulse.size() == 0; });
  check(beats == 4 && atBeat - from == 4 * FramePulse::frameMs(), "a stepped beat is one frame, a stall none extra");
  QVariantAnimation stepped;
  stepped.setDuration(10 * FramePulse::frameMs());
  stepped.setStartValue(0.0);
  stepped.setEndValue(1.0);
  int stepFrames = 0;
  QObject::connect(&stepped, &QVariantAnimation::valueChanged, [&] { ++stepFrames; });
  stepped.start();
  pumpUntil([&] { return stepped.state() == QAbstractAnimation::Stopped; }, 5000);
  check(stepFrames >= 10, "a stepped animation plays a value every frame of its duration");
  FramePulse::setStepped(false);
  check(FramePulse::now() >= atBeat, "back on the wall clock, time never runs backwards");

  // ── Half rate: while a holder lives every other beat steps nothing, so no two steps come closer than two
  // frames (load only widens the gap); the holder gone, the pulse is back at full rate.
  {
    auto holder = std::make_unique<QObject>();
    pulse.holdHalfRate(holder.get());
    check(pulse.isHalfRate(), "a live holder holds the pulse to half rate");
    QObject runner;
    QElapsedTimer wall;
    wall.start();
    qint64 last = -1, closest = 1 << 30;
    int runs = 0;
    pulse.join(&runner, [&] {
      const qint64 at = wall.elapsed();
      if (last >= 0) closest = std::min(closest, at - last);
      last = at;
      return ++runs < 6;
    });
    pumpUntil([&] { return pulse.size() == 0; });
    check(runs == 6 && closest >= 2 * FramePulse::frameMs() - 2, "held to half rate, two steps are two frames apart");
    holder.reset();
    check(!pulse.isHalfRate(), "the holder gone, the pulse is back at full rate");
  }

  // ── A skin's ground beat rests while its only window is minimised, and beats again once it is back.
  {
    QObject owner;
    int due = 0;
    GroundBeat ground(&owner, {[&] { ++due; return true; }, [](QWidget* g) { return QRegion(g->rect()); }});
    QWidget window;
    window.resize(120, 80);
    window.show();
    ground.track(&window);
    pumpUntil([&] { return due >= 2; });
    check(ground.isMoving() && due >= 2, "a shown ground beats");
    window.showMinimized();
    pumpUntil([&] { return !ground.isMoving(); });
    check(!ground.isMoving() && ground.count() == 1, "minimised, its clock rests and the ground is kept");
    const int rested = due;
    pumpUntil([&] { return due > rested; }, 80);
    check(due == rested, "…stepping nothing meanwhile");
    window.showNormal();
    pumpUntil([&] { return due > rested; });
    check(ground.isMoving() && due > rested, "back, it beats again with no paint to rejoin it");
    check(GroundBeat::isInForce(), "a look's beat in force: a theme wipe shows its ground live");
  }
  check(!GroundBeat::isInForce(), "…and none once the look lets it go");

  return failures ? 1 : 0;
}
