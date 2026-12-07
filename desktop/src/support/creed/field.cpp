#include "field.hpp"

#include "rules.hpp"

#include <algorithm>
#include <cmath>

namespace stencil::support {

  namespace {
    constexpr double TAU = 2 * 3.14159265358979323846;
    double lerp(double a, double b, double t) { return a + (b - a) * t; }
    // JS ((v - lo) % len + len) % len: fmod keeps the dividend's sign as %.
    double wrap(double v, double lo, double len) { return lo + std::fmod(std::fmod(v - lo, len) + len, len); }
  }  // namespace

  QVector<FieldMote> fieldMotes(const CreedField& spec) {
    QVector<FieldMote> out;
    out.reserve(spec.count);
    for (int i = 0; i < spec.count; ++i) {
      const auto n = [i, &spec](int k) { return creedNoise(i, spec.seed + k); };
      out.push_back({(n(0) - 0.5) * spec.spread, lerp(spec.depth[0], spec.depth[1], n(1)), (n(2) - 0.5) * spec.slab,
                     lerp(spec.size[0], spec.size[1], n(3) * n(3)), lerp(spec.alpha[0], spec.alpha[1], n(4))});
    }
    return out;
  }

  double surfaceAt(double x, double z, double t, const QVector<CrWave>& waves) {
    double sum = 0;
    for (const CrWave& w : waves) sum += w.amp * std::sin(w.kx * x + w.kz * z + TAU * w.hz * t);
    return sum;
  }

  double runOf(double z, const CreedField& spec) { return (spec.depth[1] - z) / (spec.depth[1] - spec.depth[0]); }

  std::optional<FieldPoint> projectMote(const FieldMote& m, double t, double w, double h, const CreedField& spec) {
    const double z0 = spec.depth[0], z1 = spec.depth[1], f = h * spec.focalShare;
    const double z = wrap(m.z - spec.speed * t, z0, z1 - z0);
    const double x = wrap(m.x + spec.drift * t, -spec.spread / 2, spec.spread);
    const double run = runOf(z, spec);
    const double sx = w / 2 + x * f / z, r = m.size * f / z;
    if (sx < -r || sx > w + r) return std::nullopt;
    const double lift = spec.swellPx * (1 - run) * std::sin(TAU * sx / spec.swellLength + TAU * spec.swellHz * t) +
                        spec.bobPx * std::sin(TAU * spec.bobHz * t);
    const double sy = h * spec.horizonShare + (spec.eye - surfaceAt(x, z, t, spec.waves) - m.dy) * f / z - lift;
    if (sy < -r || sy > h + r) return std::nullopt;
    const double fade = std::min({1.0, (1 - run) / spec.fadeNear, run / spec.fadeFar});
    return FieldPoint{sx, sy, r, m.alpha * std::max(0.0, fade), 1 - run};
  }

  int spriteIndex(double far, const CreedField& spec) { return std::min(spec.sprites - 1, int(std::floor(far * spec.sprites))); }

  QStringList spriteColors(const CreedField& spec) {
    QStringList out;
    for (int k = 0; k < spec.sprites; ++k) out << colorAt(spec.colors, (k + 0.5) / spec.sprites);
    return out;
  }

}  // namespace stencil::support
