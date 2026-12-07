#include "rules.hpp"

#include "../genie/neonLight.hpp"

#include <algorithm>
#include <cmath>
#include <functional>

namespace stencil::support {

  namespace {
    constexpr double PI = 3.14159265358979323846;
    double lerp(double a, double b, double t) { return a + (b - a) * t; }
    double span(const double (&r)[2], double t) { return lerp(r[0], r[1], t); }

    QVector<CrDisc> scatter(int w, int h, const CrScatter& spec, const std::function<double(double)>& radius) {
      QVector<CrDisc> out;
      for (int i = 0; i < spec.count; ++i) {
        const auto n = [i, &spec](int k) { return creedNoise(i, spec.seed + k); };
        out.push_back({round2(n(0) * w), round2(span(spec.yShare, n(1)) * h), round2(radius(n(2))), round2(span(spec.alpha, n(3)))});
      }
      return out;
    }
  }  // namespace

  double creedNoise(int i, double salt) { return genie::light::hash(i + 1, salt); }

  QVector<CrDisc> sheetDiscs(const CrSheet& spec) {
    QVector<CrDisc> discs;
    const double tile = spec.tile;
    for (int i = 0; i < spec.count; ++i) {
      const auto n = [i, &spec](int k) { return creedNoise(i, spec.seed + k); };
      const double x = n(0) * tile, y = n(1) * tile, r = span(spec.r, n(2) * n(2)), a = span(spec.alpha, n(3));
      const double reach = r + 3 * spec.blur;
      for (const double dx : {-tile, 0.0, tile})
        for (const double dy : {-tile, 0.0, tile}) {
          const double cx = x + dx, cy = y + dy;
          if (cx + reach < 0 || cx - reach > tile || cy + reach < 0 || cy - reach > tile) continue;
          discs.push_back({round2(cx), round2(cy), round2(r), round2(a)});
        }
    }
    return discs;
  }

  QVector<QPointF> wavePoints(double tile, double mid, double amplitude, double phase, int steps) {
    QVector<QPointF> out;
    for (int i = 0; i <= 2 * steps; ++i) {
      const double x = i * tile / steps;
      out.push_back({round2(x), round2(mid + amplitude * std::sin(2 * PI * x / tile + phase))});
    }
    return out;
  }

  QVector<CrMote> seaMotes(int w, int h) {
    const CreedImage& img = creedConfig().image;
    const CrSea& S = img.sea;
    const double hy = h * img.horizonShare, z0 = S.depth[0], z1 = S.depth[1];
    QVector<CrMote> motes;
    for (int i = 0; i < S.count; ++i) {
      const auto n = [i, &S](int k) { return creedNoise(i, S.seed + k); };
      const double t = n(0), z = z0 * std::pow(z1 / z0, t), k = z0 / z;
      const double x = w / 2.0 + (n(1) * 2 - 1) * S.spread * k * (w / 2.0) / 2.4;
      const double y = hy + (h - hy) * 1.08 * k;
      if (x < 0 || x > w || y > h) continue;
      motes.push_back({round2(x), round2(y), round2(std::max(0.35, S.size[1] * k * (0.4 + 0.6 * n(2))) + S.size[0] * 0.5),
                       round2(span(S.alpha, n(3)) * (0.55 + 0.45 * t)), colorAt(S.colors, t), round2(t)});
    }
    std::stable_sort(motes.begin(), motes.end(), [](const CrMote& a, const CrMote& b) { return b.t < a.t; });
    return motes;
  }

  QVector<CrDisc> hazeBlobs(int w, int h) {
    const CrScatter& H = creedConfig().image.haze;
    return scatter(w, h, H, [&H, h](double t) { return span(H.size, t) * h; });
  }

  QVector<CrDisc> bokehDiscs(int w, int h) {
    const CrScatter& B = creedConfig().image.bokeh;
    return scatter(w, h, B, [&B](double t) { return span(B.size, std::pow(t, 1.6)); });
  }

}  // namespace stencil::support
