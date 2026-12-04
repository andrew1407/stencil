#include "camo.hpp"

#include "inks.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace stencil::support {

  namespace {
    constexpr int B_SIZE = 0x100, B_MASK = 0xff, PERLIN_N = 0x1000, OCTAVES = 2, SEED = 7;
    // baseFrequency 0.05 over the 240px tile is 12 whole lattice cells, so stitching keeps the frequency as is.
    constexpr double FREQ = 0.05;
    constexpr int CELLS = 12;
    constexpr long RAND_M = 2147483647, RAND_A = 16807, RAND_Q = 127773, RAND_R = 2836;

    struct Lattice {
      std::array<int, B_SIZE + B_SIZE + 2> selector{};
      std::array<std::array<std::array<double, 2>, B_SIZE + B_SIZE + 2>, 4> gradient{};
    };

    long nextRandom(long seed) {
      long r = RAND_A * (seed % RAND_Q) - RAND_R * (seed / RAND_Q);
      return r <= 0 ? r + RAND_M : r;
    }

    const Lattice& lattice() {
      static const Lattice l = [] {
        Lattice out;
        long seed = SEED;
        int i = 0;
        for (int k = 0; k < 4; ++k)
          for (i = 0; i < B_SIZE; ++i) {
            out.selector[i] = i;
            for (int j = 0; j < 2; ++j) {
              seed = nextRandom(seed);
              out.gradient[k][i][j] = double((seed % (B_SIZE + B_SIZE)) - B_SIZE) / B_SIZE;
            }
            const double s = std::sqrt(out.gradient[k][i][0] * out.gradient[k][i][0] + out.gradient[k][i][1] * out.gradient[k][i][1]);
            out.gradient[k][i][0] /= s;
            out.gradient[k][i][1] /= s;
          }
        while (--i) {
          const int k = out.selector[i];
          seed = nextRandom(seed);
          const int j = int(seed % B_SIZE);
          out.selector[i] = out.selector[j];
          out.selector[j] = k;
        }
        for (i = 0; i < B_SIZE + 2; ++i) {
          out.selector[B_SIZE + i] = out.selector[i];
          for (int k = 0; k < 4; ++k) out.gradient[k][B_SIZE + i] = out.gradient[k][i];
        }
        return out;
      }();
      return l;
    }

    struct Stitch { int width, height, wrapX, wrapY; };

    double sCurve(double t) { return t * t * (3. - 2. * t); }
    double lerp(double t, double a, double b) { return a + t * (b - a); }

    double noise2(int channel, double vx, double vy, const Stitch& st) {
      const Lattice& l = lattice();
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
      const auto& g = l.gradient[channel];
      const auto dot = [](const std::array<double, 2>& q, double rx, double ry) { return rx * q[0] + ry * q[1]; };
      const double sx = sCurve(rx0), sy = sCurve(ry0);
      const double a = lerp(sx, dot(g[l.selector[i + by0]], rx0, ry0), dot(g[l.selector[j + by0]], rx1, ry0));
      const double b = lerp(sx, dot(g[l.selector[i + by1]], rx0, ry1), dot(g[l.selector[j + by1]], rx1, ry1));
      return lerp(sy, a, b);
    }

    double linearToSrgb(double c) { return c <= 0.0031308 ? 12.92 * c : 1.055 * std::pow(c, 1 / 2.4) - 0.055; }
  }  // namespace

  // Skia samples a pixel at (x + 1, y + 1), WebKit's one-based noise space.
  double viceTurbulence(int channel, int x, int y) {
    Stitch st{CELLS, CELLS, PERLIN_N + CELLS, PERLIN_N + CELLS};
    double sum = 0, vx = (x + 1) * FREQ, vy = (y + 1) * FREQ, ratio = 1;
    for (int octave = 0; octave < OCTAVES; ++octave) {
      sum += noise2(channel, vx, vy, st) / ratio;
      vx *= 2; vy *= 2; ratio *= 2;
      st.width *= 2; st.wrapX = 2 * st.wrapX - PERLIN_N;
      st.height *= 2; st.wrapY = 2 * st.wrapY - PERLIN_N;
    }
    return (sum + 1) / 2;   // fractalNoise: (sum·255 + 255) / 2, here on 0–1
  }

  bool isViceFleck(int x, int y) {
    const double r = std::clamp(viceTurbulence(0, x, y), 0.0, 1.0);
    return 2 * r - 0.52 >= 0.5;
  }

  QColor viceFleckColor() { return QColor::fromRgbF(float(linearToSrgb(0.51)), float(linearToSrgb(0.49)), float(linearToSrgb(0.56))); }

  const QImage& viceCamoTile() {
    static const QImage tile = [] {
      QImage img(VC_CAMO_PX, VC_CAMO_PX, QImage::Format_RGB32);
      const QRgb base = VC_CARD.rgb(), fleck = viceFleckColor().rgb();
      for (int y = 0; y < VC_CAMO_PX; ++y)
        for (int x = 0; x < VC_CAMO_PX; ++x) img.setPixel(x, y, isViceFleck(x, y) ? fleck : base);
      return img;
    }();
    return tile;
  }

}  // namespace stencil::support
