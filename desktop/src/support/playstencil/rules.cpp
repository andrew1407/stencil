#include "rules.hpp"

#include "../genie/neonLight.hpp"

#include <algorithm>
#include <cmath>

namespace stencil::support {

  namespace {
    constexpr double PI = 3.14159265358979323846;
    constexpr double TAU = 2 * PI;
    double lerp(double a, double b, double t) { return a + (b - a) * t; }
    double noise(int i, double salt) { return genie::light::hash(i + 1, salt); }
  }  // namespace

  double psCentreAt(const PsRibbon& ribbon, double u, double t) {
    double y = ribbon.yShare;
    for (const PsWave& w : ribbon.waves) y += w.amp * std::sin(TAU * (w.k * u + w.hz * t) + w.phase);
    return y;
  }

  double psSpreadAt(const PsRibbon& ribbon, double u, double t) {
    const PsWave& s = ribbon.spread;
    return lerp(ribbon.spreadShare[0], ribbon.spreadShare[1], 0.5 + 0.5 * std::sin(TAU * (s.k * u + s.hz * t) + s.phase));
  }

  double psStrandAt(const PsRibbon& ribbon, int i, double u, double t) {
    const double lag = (PI * ribbon.twistTurns * i) / std::max(1, ribbon.strands - 1);
    return psCentreAt(ribbon, u, t) + psSpreadAt(ribbon, u, t) * std::sin(TAU * (ribbon.twistK * u + ribbon.twistHz * t) + lag);
  }

  QVector<QPointF> psStrandPoints(const PsRibbon& ribbon, int i, double t, int w, int h, int steps) {
    QVector<QPointF> out;
    out.reserve(steps + 1);
    for (int n = 0; n <= steps; ++n) {
      const double u = double(n) / steps;
      out.push_back({round2(u * w), round2(psStrandAt(ribbon, i, u, t) * h)});
    }
    return out;
  }

  QVector<PsSparkleSeed> psSparkleSeeds(const PsSparkles& spec) {
    QVector<PsSparkleSeed> out;
    for (int i = 0; i < spec.count; ++i) {
      const auto n = [i, &spec](int k) { return noise(i, spec.seed + k); };
      const double r = n(3);
      out.push_back({n(0), (n(1) - 0.5) * 2 * spec.spreadShare * n(2), lerp(spec.r[0], spec.r[1], r * r),
                     lerp(spec.hz[0], spec.hz[1], n(4)), TAU * n(5)});
    }
    return out;
  }

  PsSparkle psSparkleAt(const PsSparkleSeed& s, double t, int w, int h, const PsSparkles& spec, const PsRibbon& ribbon) {
    const double u = std::fmod(std::fmod(s.u + spec.drift * t, 1.0) + 1.0, 1.0);
    const double lit = 0.5 + 0.5 * std::sin(TAU * s.hz * t + s.phase);
    const double edge = std::min({1.0, u / 0.08, (1 - u) / 0.08});
    return {round2(u * w), round2((psCentreAt(ribbon, u, t) + s.dy) * h), s.r,
            round2(lerp(spec.alpha[0], spec.alpha[1], lit * lit) * edge)};
  }

}  // namespace stencil::support
