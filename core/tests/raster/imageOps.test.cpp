#include "doctest.h"
#include "imageOps.hpp"

#include <cstdint>
#include <limits>
#include <vector>

using namespace stencil::core;

namespace {
  // Build a w*h RGBA image where each pixel's R channel encodes its index, so a
  // moved pixel is identifiable.
  std::vector<std::uint8_t> ramp(int w, int h) {
    std::vector<std::uint8_t> v(static_cast<std::size_t>(w) * h * 4, 0);
    for (int i = 0; i < w * h; ++i) {
      v[i * 4 + 0] = static_cast<std::uint8_t>(i);
      v[i * 4 + 3] = 255;
    }
    return v;
  }
}  // namespace

TEST_CASE("normalizeQuarters wraps into 0..3") {
  CHECK(normalizeQuarters(0) == 0);
  CHECK(normalizeQuarters(-1) == 3);
  CHECK(normalizeQuarters(3) == 3);
  CHECK(normalizeQuarters(4) == 0);
  CHECK(normalizeQuarters(5) == 1);
}

TEST_CASE("rotatedDims swaps on odd turns") {
  int ow = 0, oh = 0;
  rotatedDims(4, 2, 0, ow, oh); CHECK((ow == 4 && oh == 2));
  rotatedDims(4, 2, 1, ow, oh); CHECK((ow == 2 && oh == 4));
  rotatedDims(4, 2, 2, ow, oh); CHECK((ow == 4 && oh == 2));
  rotatedDims(4, 2, 3, ow, oh); CHECK((ow == 2 && oh == 4));
}

TEST_CASE("cropImageRGBA copies a sub-rect and zero-pads out of bounds") {
  auto src = ramp(2, 2);  // indices 0,1 / 2,3
  std::vector<std::uint8_t> dst(1 * 1 * 4, 7);
  cropImageRGBA(src.data(), 2, 2, 1, 0, 1, 1, dst.data());  // pixel index 1
  CHECK(dst[0] == 1);
  CHECK(dst[3] == 255);

  std::vector<std::uint8_t> oob(1 * 1 * 4, 7);
  cropImageRGBA(src.data(), 2, 2, 5, 5, 1, 1, oob.data());  // outside
  CHECK(oob[0] == 0);
  CHECK(oob[3] == 0);
}

// A negative-origin crop straddling the source edge: the overlap is copied, the rim
// zero-padded. Every front-end feeds rx/ry from user drags, so this path must be exact.
TEST_CASE("cropImageRGBA zero-pads the rim of a negative-origin partial overlap") {
  auto src = ramp(2, 2);  // R: (0,0)=0 (1,0)=1 (0,1)=2 (1,1)=3, alpha 255
  std::vector<std::uint8_t> dst(3 * 3 * 4, 9);
  cropImageRGBA(src.data(), 2, 2, -1, -1, 3, 3, dst.data());
  auto R = [&](int dx, int dy) { return dst[(dy * 3 + dx) * 4 + 0]; };
  auto A = [&](int dx, int dy) { return dst[(dy * 3 + dx) * 4 + 3]; };
  // Top row and left column map to negative source coords -> fully transparent.
  for (int dx = 0; dx < 3; ++dx) { CHECK(R(dx, 0) == 0); CHECK(A(dx, 0) == 0); }
  for (int dy = 0; dy < 3; ++dy) { CHECK(R(0, dy) == 0); CHECK(A(0, dy) == 0); }
  // The overlapping bottom-right 2x2 carries the source pixels (alpha restored).
  CHECK(R(1, 1) == 0); CHECK(A(1, 1) == 255);  // src(0,0)
  CHECK(R(2, 1) == 1); CHECK(A(2, 1) == 255);  // src(1,0)
  CHECK(R(1, 2) == 2); CHECK(A(1, 2) == 255);  // src(0,1)
  CHECK(R(2, 2) == 3); CHECK(A(2, 2) == 255);  // src(1,1)
}

// A rect whose rows or columns run past INT_MAX is outside every image: transparent, and the
// row index is computed without overflowing (the sanitizer leg fails on a wrapped int).
TEST_CASE("cropImageRGBA: a rect at the far end of int is transparent, not wrapped") {
  auto src = ramp(2, 2);
  const int far = std::numeric_limits<int>::max();
  const int origins[][2] = {{0, far}, {far, 0}, {far, far}, {0, far - 1}, {-far, -far}, {0, -far}};
  for (const auto& o : origins) {
    std::vector<std::uint8_t> dst(2 * 3 * 4, 7);
    cropImageRGBA(src.data(), 2, 2, o[0], o[1], 2, 3, dst.data());
    CHECK(dst == std::vector<std::uint8_t>(2 * 3 * 4, 0));
  }
}

// The guards an adapter's banding leans on: a null buffer or an empty rect writes nothing,
// and a row range is clamped to the destination.
TEST_CASE("imageOps: null buffers and empty sizes write nothing; row ranges clamp") {
  auto src = ramp(2, 2);
  std::vector<std::uint8_t> dst(2 * 2 * 4, 7);
  const auto untouched = dst;
  cropImageRows(nullptr, 2, 2, 0, 0, 2, 2, dst.data(), 0, 2);
  cropImageRows(src.data(), 2, 2, 0, 0, 2, 2, nullptr, 0, 2);
  cropImageRows(src.data(), 2, 2, 0, 0, 0, 2, dst.data(), 0, 2);
  cropImageRows(src.data(), 2, 2, 0, 0, 2, 0, dst.data(), 0, 2);
  cropImageRows(src.data(), 2, 2, 0, 0, 2, -3, dst.data(), -5, 9);
  rotateImageRows(nullptr, 2, 2, 1, dst.data(), 0, 2);
  rotateImageRows(src.data(), 2, 2, 1, nullptr, 0, 2);
  rotateImageRows(src.data(), 0, 2, 1, dst.data(), 0, 2);
  rotateImageRows(src.data(), 2, -1, 2, dst.data(), 0, 2);
  mirrorImageRows(nullptr, 2, 2, dst.data(), 0, 2);
  mirrorImageRows(src.data(), 2, 2, nullptr, 0, 2);
  mirrorImageRows(src.data(), 0, 2, dst.data(), 0, 2);
  mirrorImageRows(src.data(), 2, 0, dst.data(), 0, 2);
  CHECK(dst == untouched);
  cropImageRows(src.data(), 2, 2, 0, 0, 2, 2, dst.data(), -4, 99);
  CHECK(dst == src);
  for (int q = 0; q < 4; ++q) {
    std::vector<std::uint8_t> whole(2 * 2 * 4, 0), ranged(2 * 2 * 4, 0);
    rotateImageRGBA(src.data(), 2, 2, q, whole.data());
    rotateImageRows(src.data(), 2, 2, q, ranged.data(), -4, 99);
    CHECK(ranged == whole);
  }
}

// The tiled 90°/270° path against the definition, pixel by pixel, on a size that is no multiple
// of the tile: dst(ox, oy) = src(oy, h-1-ox) clockwise, src(w-1-oy, ox) counter-clockwise.
TEST_CASE("rotateImageRGBA: the tiled quarter turns match the per-pixel definition") {
  const int w = 71, h = 37;
  std::vector<std::uint8_t> src(static_cast<std::size_t>(w) * h * 4);
  for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
    std::uint8_t* p = src.data() + (static_cast<std::size_t>(y) * w + x) * 4;
    p[0] = static_cast<std::uint8_t>(x); p[1] = static_cast<std::uint8_t>(y);
    p[2] = static_cast<std::uint8_t>(x ^ y); p[3] = 255;
  }
  for (int q : {1, 3}) {
    std::vector<std::uint8_t> dst(src.size(), 0);
    rotateImageRGBA(src.data(), w, h, q, dst.data());  // out dims h x w
    int wrong = 0;
    for (int oy = 0; oy < w; ++oy) for (int ox = 0; ox < h; ++ox) {
      const int sx = q == 1 ? oy : w - 1 - oy, sy = q == 1 ? h - 1 - ox : ox;
      const std::uint8_t* got = dst.data() + (static_cast<std::size_t>(oy) * h + ox) * 4;
      const std::uint8_t* want = src.data() + (static_cast<std::size_t>(sy) * w + sx) * 4;
      if (got[0] != want[0] || got[1] != want[1] || got[2] != want[2] || got[3] != want[3]) ++wrong;
    }
    CHECK(wrong == 0);
  }
}

TEST_CASE("rotateImageRGBA 90 clockwise maps a 2x1 row to a column") {
  auto src = ramp(2, 1);  // [A=0][B=1]
  std::vector<std::uint8_t> dst(1 * 2 * 4, 0);
  rotateImageRGBA(src.data(), 2, 1, 1, dst.data());  // out dims 1x2
  CHECK(dst[0 * 4 + 0] == 0);  // top    = A
  CHECK(dst[1 * 4 + 0] == 1);  // bottom = B
}

TEST_CASE("rotateImageRGBA 180 reverses pixel order") {
  auto src = ramp(2, 2);  // R = 0,1 / 2,3
  std::vector<std::uint8_t> dst(2 * 2 * 4, 0);  // out dims 2x2
  rotateImageRGBA(src.data(), 2, 2, 2, dst.data());
  CHECK(dst[0 * 4 + 0] == 3);  // pixels run in reverse
  CHECK(dst[1 * 4 + 0] == 2);
  CHECK(dst[2 * 4 + 0] == 1);
  CHECK(dst[3 * 4 + 0] == 0);
}

TEST_CASE("rotateImageRGBA 270 clockwise is the inverse of 90") {
  auto src = ramp(2, 1);  // [A=0][B=1]
  std::vector<std::uint8_t> dst(1 * 2 * 4, 0);  // out dims 1x2
  rotateImageRGBA(src.data(), 2, 1, 3, dst.data());
  CHECK(dst[0 * 4 + 0] == 1);  // top    = B  (opposite of the 90° case)
  CHECK(dst[1 * 4 + 0] == 0);  // bottom = A
}

TEST_CASE("mirrorImageRGBA reverses each row and keeps the rows in place") {
  auto src = ramp(3, 2);  // R = 0,1,2 / 3,4,5
  std::vector<std::uint8_t> dst(3 * 2 * 4, 0);
  mirrorImageRGBA(src.data(), 3, 2, dst.data());
  CHECK(dst[0 * 4] == 2); CHECK(dst[1 * 4] == 1); CHECK(dst[2 * 4] == 0);
  CHECK(dst[3 * 4] == 5); CHECK(dst[4 * 4] == 4); CHECK(dst[5 * 4] == 3);
  std::vector<std::uint8_t> banded(dst.size(), 0);
  mirrorImageRows(src.data(), 3, 2, banded.data(), 1, 9);   // the range clamps
  mirrorImageRows(src.data(), 3, 2, banded.data(), 0, 1);
  CHECK(banded == dst);
}

TEST_CASE("fillRGBA writes a solid colour") {
  std::vector<std::uint8_t> buf(2 * 4, 0);
  fillRGBA(buf.data(), 2, 10, 20, 30, 40);
  CHECK(buf[0] == 10); CHECK(buf[1] == 20); CHECK(buf[2] == 30); CHECK(buf[3] == 40);
  CHECK(buf[4] == 10); CHECK(buf[7] == 40);
}
