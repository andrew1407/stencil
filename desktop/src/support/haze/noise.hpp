#pragma once
// A seamless fractal-noise haze (browser css/destiny/tokens.css --ds-smoke, css/creed/tokens.css --cr-fog, css/vice/
// tokens.css --vc-camo): an SVG feTurbulence fractalNoise stitched to its square tile, then an feColorMatrix that paints
// one flat colour at an alpha read off the noise's red, in linearRGB as color-interpolation-filters has it. The SVG
// spec's reference noise, sampled one pixel in as Skia does and stitched before the lattice wraps, as Chrome.
#include <QImage>

namespace stencil::support {

  struct NoiseHaze {
    int tile = 420;              // px, square
    double frequency = 0.006;    // baseFrequency before stitching rounds it to whole lattice cells across the tile
    int octaves = 4, seed = 4;
    double rgb[3] = {0, 0, 0};   // the matrix's constant colour, linearRGB 0–1
    double alphaK = 1, alphaB = 0;   // alpha = alphaK · red + alphaB
  };

  // feTurbulence's red (0–1, before clamping) at the tile's pixel (x, y).
  double hazeNoise(const NoiseHaze& h, int x, int y);
  // The tile, premultiplied, computed per call.
  QImage hazeTile(const NoiseHaze& h);
  // A linearRGB channel (0–1) brought out to sRGB.
  double linearToSrgb(double c);

}  // namespace stencil::support
