#include "camo.hpp"

#include "inks.hpp"
#include "../haze/noise.hpp"

#include <algorithm>

namespace stencil::support {

  namespace {
    // baseFrequency 0.05 over the 240px tile is 12 whole lattice cells, so stitching keeps the frequency as is.
    constexpr NoiseHaze CAMO{VC_CAMO_PX, 0.05, 2, 7};
  }  // namespace

  double viceTurbulence(int x, int y) { return hazeNoise(CAMO, x, y); }

  bool isViceFleck(int x, int y) {
    const double r = std::clamp(viceTurbulence(x, y), 0.0, 1.0);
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
