#include "rules.hpp"

#include "config.hpp"
#include "../genie/neonLight.hpp"

#include <cmath>

namespace stencil::support {

  namespace {
    constexpr double PI = 3.14159265358979323846;
    double lerp(double a, double b, double t) { return a + (b - a) * t; }
    QPointF at(double cx, double cy, double a, double r) { return {cx + r * std::cos(a), cy + r * std::sin(a)}; }
    Ember ember(const QPointF& p, double len, double wid, double rot, double alpha, const QString& color) {
      return {round2(p.x()), round2(p.y()), round2(len), round2(wid), round2(rot), round2(alpha), color};
    }
  }  // namespace

  double destinyNoise(int i, double salt) { return genie::light::hash(i + 1, salt); }

  QVector<Ember> burstEmbers(int w, int h) {
    const DsBurst& B = destinyConfig().image.burst;
    const double cx = w * B.cxShare, cy = h * B.cyShare, R = h * B.rShare, r0 = h * B.innerShare;
    QVector<Ember> out;
    out.reserve(B.count);
    for (int i = 0; i < B.count; ++i) {
      const auto n = [i, &B](int k) { return destinyNoise(i, B.seed + k); };
      const double a = n(0) * 2 * PI, t = std::pow(n(1), 1.35), r = lerp(r0, R, t), heat = 1 - t;
      out.push_back(ember(at(cx, cy, a, r), lerp(B.length[0], B.length[1], n(2) * (0.35 + 0.65 * heat)),
                          lerp(B.width[0], B.width[1], n(3) * (0.4 + 0.6 * heat)), a + B.swirl + (n(4) - 0.5) * 2 * B.jitter,
                          lerp(B.alpha[0], B.alpha[1], n(5)) * (0.45 + 0.55 * heat), colorAt(B.colors, t)));
    }
    return out;
  }

  SigilTriangle sigilTriangle(int w, int h) {
    const DsBurst& B = destinyConfig().image.burst;
    const DsSigil& S = destinyConfig().image.sigil;
    const double cx = w * B.cxShare, cy = h * (B.cyShare + S.dropShare), R = h * S.rShare, band = R * S.bandShare;
    const auto corners = [cx, cy](double r) {
      QVector<QPointF> pts;
      for (const double d : {-90.0, 30.0, 150.0}) {
        const QPointF p = at(cx, cy, d * PI / 180, r);
        pts.push_back({round2(p.x()), round2(p.y())});
      }
      return pts;
    };
    return {round2(cx), round2(cy), round2(R), corners(R), corners(R - 2 * band)};
  }

  QVector<Ember> swirlEmbers(int w, int h) {
    const SigilTriangle tri = sigilTriangle(w, h);
    const DsSigil& S = destinyConfig().image.sigil;
    const DsEmberSpec& W = S.swirl;
    const double reach = tri.R * (1 - 2 * S.bandShare) * 0.8;
    QVector<Ember> out;
    out.reserve(W.count);
    for (int i = 0; i < W.count; ++i) {
      const auto n = [i, &W](int k) { return destinyNoise(i, W.seed + k); };
      const double t = n(1), a = n(0) * 2 * PI + t * 2.6;
      out.push_back(ember(at(tri.cx, tri.cy, a, reach * lerp(0.08, 1, t)), lerp(W.length[0], W.length[1], n(2)),
                          lerp(W.width[0], W.width[1], n(3)), a + PI / 2 + 0.35, lerp(W.alpha[0], W.alpha[1], n(4)),
                          colorAt(W.colors, t)));
    }
    return out;
  }

}  // namespace stencil::support
