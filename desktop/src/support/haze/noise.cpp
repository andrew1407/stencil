#include "noise.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace stencil::support {

  namespace {
    constexpr int B_SIZE = 0x100, B_MASK = 0xff, PERLIN_N = 0x1000;
    constexpr long RAND_M = 2147483647, RAND_A = 16807, RAND_Q = 127773, RAND_R = 2836;

    struct Lattice {
      std::array<int, B_SIZE + B_SIZE + 2> selector{};
      std::array<std::array<double, 2>, B_SIZE + B_SIZE + 2> gradient{};   // the red channel's alone
    };

    long nextRandom(long seed) {
      const long r = RAND_A * (seed % RAND_Q) - RAND_R * (seed / RAND_Q);
      return r <= 0 ? r + RAND_M : r;
    }

    // The reference init: four channels' gradients drawn in turn (red first), then the selector shuffled.
    std::unique_ptr<Lattice> latticeOf(long seed) {
      auto out = std::make_unique<Lattice>();
      std::array<std::array<double, 2>, B_SIZE> drawn{};
      int i = 0;
      for (int k = 0; k < 4; ++k)
        for (i = 0; i < B_SIZE; ++i) {
          out->selector[i] = i;
          double g[2];
          for (double& v : g) { seed = nextRandom(seed); v = double((seed % (B_SIZE + B_SIZE)) - B_SIZE) / B_SIZE; }
          const double s = std::sqrt(g[0] * g[0] + g[1] * g[1]);
          if (k == 0) drawn[i] = {g[0] / s, g[1] / s};
        }
      while (--i) {
        const int k = out->selector[i];
        seed = nextRandom(seed);
        const int j = int(seed % B_SIZE);
        out->selector[i] = out->selector[j];
        out->selector[j] = k;
      }
      for (i = 0; i < B_SIZE + B_SIZE + 2; ++i) {
        out->gradient[i] = drawn[i % B_SIZE];
        if (i >= B_SIZE) out->selector[i] = out->selector[i - B_SIZE];
      }
      return out;
    }

    struct Stitch { int width, height, wrapX, wrapY; };
    double sCurve(double t) { return t * t * (3. - 2. * t); }
    double lerp(double t, double a, double b) { return a + t * (b - a); }

    double noise2(const Lattice& l, double vx, double vy, const Stitch& st) {
      const double tx = vx + PERLIN_N, ty = vy + PERLIN_N;
      int bx0 = int(std::floor(tx)), by0 = int(std::floor(ty)), bx1 = bx0 + 1, by1 = by0 + 1;
      const double rx0 = tx - bx0, ry0 = ty - by0, rx1 = rx0 - 1, ry1 = ry0 - 1;
      // Stitched before the lattice wraps: the reference code masks first, which leaves stitching a no-op.
      if (bx0 >= st.wrapX) bx0 -= st.width;
      if (bx1 >= st.wrapX) bx1 -= st.width;
      if (by0 >= st.wrapY) by0 -= st.height;
      if (by1 >= st.wrapY) by1 -= st.height;
      bx0 &= B_MASK; bx1 &= B_MASK; by0 &= B_MASK; by1 &= B_MASK;
      const int i = l.selector[bx0], j = l.selector[bx1];
      const auto dot = [](const std::array<double, 2>& q, double rx, double ry) { return rx * q[0] + ry * q[1]; };
      const double sx = sCurve(rx0), sy = sCurve(ry0);
      const double a = lerp(sx, dot(l.gradient[l.selector[i + by0]], rx0, ry0), dot(l.gradient[l.selector[j + by0]], rx1, ry0));
      const double b = lerp(sx, dot(l.gradient[l.selector[i + by1]], rx0, ry1), dot(l.gradient[l.selector[j + by1]], rx1, ry1));
      return lerp(sy, a, b);
    }

    // stitchTiles: the frequency moved to the nearer whole number of cells across the tile.
    double stitched(double f, int tile) {
      const double lo = std::floor(tile * f) / tile, hi = std::ceil(tile * f) / tile;
      return lo > 0 && f / lo < hi / f ? lo : hi;
    }

  }  // namespace

  double linearToSrgb(double c) { return c <= 0.0031308 ? 12.92 * c : 1.055 * std::pow(c, 1 / 2.4) - 0.055; }

  double hazeNoise(const NoiseHaze& h, int x, int y) {
    static thread_local std::unique_ptr<Lattice> kept;
    static thread_local int keptSeed = -1;
    if (!kept || keptSeed != h.seed) { kept = latticeOf(h.seed); keptSeed = h.seed; }
    const double f = stitched(h.frequency, h.tile);
    const int cells = int(std::lround(h.tile * f));
    Stitch st{cells, cells, PERLIN_N + cells, PERLIN_N + cells};
    double sum = 0, vx = (x + 1) * f, vy = (y + 1) * f, ratio = 1;
    for (int octave = 0; octave < h.octaves; ++octave) {
      sum += noise2(*kept, vx, vy, st) / ratio;
      vx *= 2; vy *= 2; ratio *= 2;
      st.width *= 2; st.wrapX = 2 * st.wrapX - PERLIN_N;
      st.height *= 2; st.wrapY = 2 * st.wrapY - PERLIN_N;
    }
    return (sum + 1) / 2;
  }

  QImage hazeTile(const NoiseHaze& h) {
    QImage img(h.tile, h.tile, QImage::Format_ARGB32_Premultiplied);
    const double r = linearToSrgb(h.rgb[0]), g = linearToSrgb(h.rgb[1]), b = linearToSrgb(h.rgb[2]);
    for (int y = 0; y < h.tile; ++y) {
      auto* row = reinterpret_cast<QRgb*>(img.scanLine(y));
      for (int x = 0; x < h.tile; ++x) {
        const double a = std::clamp(h.alphaK * std::clamp(hazeNoise(h, x, y), 0.0, 1.0) + h.alphaB, 0.0, 1.0);
        row[x] = qRgba(int(std::lround(r * a * 255)), int(std::lround(g * a * 255)), int(std::lround(b * a * 255)), int(std::lround(a * 255)));
      }
    }
    return img;
  }

}  // namespace stencil::support
