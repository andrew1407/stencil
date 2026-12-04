#pragma once
// The vice skin's speckled grey (browser css/vice/tokens.css --vc-camo): feTurbulence fractalNoise, baseFrequency
// 0.05, two octaves, seed 7, stitched to its 240px tile, the red channel cut by feColorMatrix and a discrete alpha.
// The SVG spec's reference noise, sampled one pixel in as Skia does and stitched before the lattice wraps, as Chrome.
#include <QColor>
#include <QImage>

namespace stencil::support {

  inline constexpr int VC_CAMO_PX = 240;
  // feTurbulence's colour value (0–1, before clamping) of `channel` at the tile's pixel (x, y).
  double viceTurbulence(int channel, int x, int y);
  // A fleck where the matrix's alpha 2r − 0.52 reaches the discrete table's half.
  bool isViceFleck(int x, int y);
  // The fleck's grey: the matrix's 0.51 0.49 0.56, linearRGB (color-interpolation-filters) brought out to sRGB.
  QColor viceFleckColor();
  // The tile on the card's #5d5867, computed once.
  const QImage& viceCamoTile();

}  // namespace stencil::support
