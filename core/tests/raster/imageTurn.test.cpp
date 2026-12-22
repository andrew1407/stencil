#include "doctest.h"
#include "imageOps.hpp"

#include <vector>

using namespace stencil::core;

namespace {
  // A w x h opaque picture whose pixel i is (i, 2i, 3i, 255).
  std::vector<std::uint8_t> ramp(int w, int h) {
    std::vector<std::uint8_t> px(static_cast<std::size_t>(w) * h * 4);
    for (int i = 0; i < w * h; ++i) {
      px[i * 4] = static_cast<std::uint8_t>(i);
      px[i * 4 + 1] = static_cast<std::uint8_t>(2 * i);
      px[i * 4 + 2] = static_cast<std::uint8_t>(3 * i);
      px[i * 4 + 3] = 255;
    }
    return px;
  }
  int red(const std::vector<std::uint8_t>& px, int w, int x, int y) { return px[(y * w + x) * 4]; }
  int alpha(const std::vector<std::uint8_t>& px, int w, int x, int y) { return px[(y * w + x) * 4 + 3]; }
}

TEST_CASE("turnImageRGBA: no turn copies, a half turn about the centre lands pixel on pixel") {
  const auto src = ramp(3, 2);
  std::vector<std::uint8_t> dst(src.size());
  turnImageRGBA(src.data(), 3, 2, Turn{}, dst.data());
  CHECK(dst == src);
  turnImageRGBA(src.data(), 3, 2, Turn{180, 0, 0}, dst.data());
  for (int y = 0; y < 2; ++y)
    for (int x = 0; x < 3; ++x) CHECK(red(dst, 3, x, y) == red(src, 3, 2 - x, 1 - y));
}

TEST_CASE("turnImageRGBA: a quarter turn of a square is the clockwise turn, a shift leaves a transparent edge") {
  const auto src = ramp(4, 4);
  std::vector<std::uint8_t> dst(src.size());
  turnImageRGBA(src.data(), 4, 4, Turn{90, 0, 0}, dst.data());
  for (int y = 0; y < 4; ++y)
    for (int x = 0; x < 4; ++x) CHECK(red(dst, 4, x, y) == red(src, 4, y, 3 - x));
  turnImageRGBA(src.data(), 4, 4, Turn{0, 1, 0}, dst.data());
  for (int y = 0; y < 4; ++y) {
    CHECK(alpha(dst, 4, 0, y) == 0);
    for (int x = 1; x < 4; ++x) CHECK(red(dst, 4, x, y) == red(src, 4, x - 1, y));
  }
}

TEST_CASE("turnImageRGBA: an eighth turn clears the corners and keeps the middle opaque; rows split cleanly") {
  const int w = 40, h = 40;
  const auto src = ramp(w, h);
  std::vector<std::uint8_t> whole(src.size()), parts(src.size());
  turnImageRGBA(src.data(), w, h, Turn{45, 0, 0}, whole.data());
  CHECK(alpha(whole, w, 0, 0) == 0);
  CHECK(alpha(whole, w, w - 1, h - 1) == 0);
  CHECK(alpha(whole, w, w / 2, h / 2) == 255);
  turnImageRows(src.data(), w, h, Turn{45, 0, 0}, parts.data(), 0, 17);
  turnImageRows(src.data(), w, h, Turn{45, 0, 0}, parts.data(), 17, h);
  CHECK(parts == whole);
}
