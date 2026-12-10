#pragma once
// The CSS shadow of a rounded box by its definition: the box's coverage convolved with a Gaussian of sigma blur / 2.
// Each row of the shape is one exact span, so a row's pass across is a difference of two erfs; the straight band's
// pass down is closed too, and the corners' rows are summed by Simpson's rule at an eighth of a dot. Device px.
#include <vector>

namespace stencil::support {

  // The alpha (0–1) at each pixel's centre of a w×h image whose box, `width`×`height` with corners of `radius`, lies
  // `inset` px in from its top left, under a Gaussian of `sigma`.
  std::vector<float> roundedShadowAlpha(int w, int h, double width, double height, double radius, double inset, double sigma);

}  // namespace stencil::support
