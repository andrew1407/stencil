#pragma once
// The Visuals "Animation speed" and the clock every tuned length plays on: the range (common/config/motion.json),
// the stored speed, the duration scale and the tuned start. Header-only, as support/motionPrefs.hpp, which includes it.
// Browser twin: ui/motion/motionPrefs.js MOTION_SPEED / motionMs / motionClock.
#include "../look/Look.hpp"
#include <QAbstractAnimation>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLatin1String>
#include <QString>
#include <QVariantAnimation>
#include <QtGlobal>
#include <algorithm>
#include <cmath>

namespace stencil::support {

  // The Visuals "Animation speed": common/config/motion.json `speed`, read once.
  struct MotionSpeedRange {
    double min = 0.1;
    double max = 1.0;
    double def = 0.37;
    double step = 0.01;
  };
  inline const MotionSpeedRange& motionSpeedRange() {
    static const MotionSpeedRange r = [] {
      MotionSpeedRange out;
      QFile f(QStringLiteral(":/config/motion.json"));
      if (!f.open(QIODevice::ReadOnly)) return out;
      const QJsonObject s = QJsonDocument::fromJson(f.readAll()).object().value(QLatin1String("speed")).toObject();
      out.min = s.value(QLatin1String("min")).toDouble(out.min);
      out.max = s.value(QLatin1String("max")).toDouble(out.max);
      out.def = s.value(QLatin1String("default")).toDouble(out.def);
      out.step = s.value(QLatin1String("step")).toDouble(out.step);
      return out;
    }();
    return r;
  }
  // Browser twin: motionPrefs.js clampMotionSpeed — NaN is the default, hundredths otherwise.
  inline double clampMotionSpeed(double v) {
    const MotionSpeedRange& r = motionSpeedRange();
    if (!std::isfinite(v)) return r.def;
    return std::round(std::clamp(v, r.min, r.max) * 100.0) / 100.0;
  }
  namespace detail {
    struct SpeedState { double speed = motionSpeedRange().def; };
    inline double& motionSpeedState() { return lookSlot<SpeedState>().speed; }
    inline double& motionPaceState() { static double p = 1.0; return p; }
  }  // namespace detail
  inline double motionSpeed() { return detail::motionSpeedState(); }
  inline void setMotionSpeed(double v) { detail::motionSpeedState() = clampMotionSpeed(v); }
  // Duration multiplier: exactly 1 at the default, so every tuned length plays as tuned.
  inline double motionScale() { return motionSpeedRange().def / motionSpeed() * detail::motionPaceState(); }
  inline int motionMs(int ms) {
    const double k = motionScale();
    if (k == 1.0 || ms <= 0) return ms;
    return std::max(1, int(std::lround(ms * k)));
  }
  // An elapsed real clock read on the tuned timeline, for painters that drive their own frames: a
  // play keeps the scale it started with, so a change mid-flight never jumps it.
  inline qint64 motionElapsed(qint64 realMs, double scale) {
    return scale == 1.0 ? realMs : qint64(std::llround(double(realMs) / scale));
  }
  inline qint64 motionElapsed(qint64 realMs) { return motionElapsed(realMs, motionScale()); }
  // An animation started at its tuned length, scaled by the speed in force as it starts.
  inline void startTuned(QVariantAnimation* anim, int ms,
                         QAbstractAnimation::DeletionPolicy policy = QAbstractAnimation::KeepWhenStopped) {
    anim->setDuration(motionMs(ms));
    anim->start(policy);
  }

}  // namespace stencil::support
