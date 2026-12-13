// The coverage stroke's work, counted rather than timed: the always-run half of the stroke
// speed-up bench (benchGeometry.test.cpp), over the same scene and against the same stamper.
// Pixel visits, not milliseconds, so the ratio holds on any machine and under the sanitizers.
#include "doctest.h"

#include "discStamp.hpp"
#include "rasterize.hpp"
#include "strokeCoverage.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <thread>
#include <vector>

using namespace stencil::core;

namespace {
  // The definition the pass must equal: full ink within radius - 0.5 of the path, a 1 px rim
  // falling to nothing at radius + 0.5, by the pixel centre's distance to the nearest segment.
  double pathCoverage(const std::vector<Point>& pts, double thickness, double px, double py) {
    double best = HUGE_VAL;
    for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
      const double vx = pts[i + 1].x - pts[i].x, vy = pts[i + 1].y - pts[i].y;
      const double t = std::clamp(((px - pts[i].x) * vx + (py - pts[i].y) * vy) / (vx * vx + vy * vy), 0.0, 1.0);
      best = std::min(best, std::hypot(px - (pts[i].x + t * vx), py - (pts[i].y + t * vy)));
    }
    return std::clamp(std::max(thickness * 0.5, 0.5) + 0.5 - best, 0.0, 1.0);
  }

  struct Stroke {
    std::vector<Point> pts;
    double thickness;
    bool inks;  // whether any of it reaches the image
  };

  // Pixels whose alpha is more than one step off the definition's, or -1 when `inks` is wrong.
  int strokeMismatches(const Stroke& s, int w, int h) {
    std::vector<std::uint8_t> buf(static_cast<std::size_t>(w) * h * 4, 0);
    coverage::strokePolyline(buf.data(), w, h, s.pts, false, s.thickness, nullptr, Rgba{255, 255, 255, 255});
    int wrong = 0, inked = 0;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
      const int got = buf[(static_cast<std::size_t>(y) * w + x) * 4 + 3];
      const int want = static_cast<int>(pathCoverage(s.pts, s.thickness, x + 0.5, y + 0.5) * 255 + 0.5);
      wrong += std::abs(got - want) > 1 ? 1 : 0;
      inked += got > 0 ? 1 : 0;
    }
    return (inked > 0) == s.inks ? wrong : -1;
  }
}  // namespace

// Paths that start, end or lie far outside a small image: the segment clip and the column clamp
// both bind. A fresh thread's scratch row is exactly `w` wide, so a column past it is a heap
// overflow the sanitizer leg sees.
TEST_CASE("a stroke through and far past the image inks exactly the pixels within its reach") {
  const int w = 40, h = 30;
  const std::vector<Stroke> strokes = {
      {{{-500, -400}, {600, 500}}, 7, true},        // clipped at both ends
      {{{-1e6, 15.25}, {1e6, 15.25}}, 9, true},     // every row span clamps to [0, w)
      {{{20, 15}, {1e7, 15.5}}, 3, true},           // leaves through the right edge
      {{{-2.5, -100}, {-2.5, 200}}, 7, true},       // outside the left edge, its rim inside
      {{{-10, -100}, {-10, 200}}, 7, false},        // parallel to an edge, out of reach
      {{{100, -50}, {200, -60}}, 7, false},         // wholly outside
      {{{-50, 10}, {90, 20}}, 100, true},           // wider than the image: the full-ink span clamps
      {{{5, 5}, {300, 8}, {20, 28}, {-200, -100}}, 5, true}};
  std::vector<int> wrong(strokes.size(), -2);
  std::thread([&] {
    for (std::size_t i = 0; i < strokes.size(); ++i) wrong[i] = strokeMismatches(strokes[i], w, h);
  }).join();
  for (std::size_t i = 0; i < strokes.size(); ++i) {
    CAPTURE(i);
    CHECK(wrong[i] == 0);
  }
}

TEST_CASE("the coverage stroke examines a tenth of the pixels a disc stamper does") {
  const Line ln = discStamp::scene();
  const coverage::StrokeWork pass = coverage::strokeWork(
      discStamp::SCENE_W, discStamp::SCENE_H, ln.points, false, ln.thickness, nullptr);
  const std::size_t naive = discStamp::visits(ln);
  MESSAGE("pixel visits: coverage pass=" << pass.visits << " (" << pass.blends
                                         << " blends)  disc stamper=" << naive);
  CHECK(pass.blends > 0);
  CHECK(pass.blends <= pass.visits);
  CHECK(pass.visits * 10 <= naive);  // O(length x thickness) against O(length x thickness^2)
}

TEST_CASE("strokeWork counts the pass rasterizeLine draws: one blend per inked pixel") {
  const int w = 64, h = 48;
  Line ln = discStamp::scene();
  ln.points = {{4, 4}, {60, 40}, {10, 44}};
  ln.thickness = 6.0;
  ln.color = "#3366ff";
  std::vector<std::uint8_t> buf(static_cast<std::size_t>(w) * h * 4, 0);
  rasterizeLine(buf.data(), w, h, ln);
  std::size_t inked = 0;
  for (std::size_t i = 3; i < buf.size(); i += 4) inked += buf[i] > 0 ? 1 : 0;
  const coverage::StrokeWork pass = coverage::strokeWork(w, h, ln.points, false, ln.thickness, nullptr);
  CHECK(inked > 0);
  CHECK(pass.blends >= inked);  // a blend under half an alpha step leaves its pixel untouched
  CHECK(pass.blends <= inked + inked / 10);
}
