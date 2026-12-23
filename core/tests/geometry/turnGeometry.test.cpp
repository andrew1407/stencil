#include <cmath>

#include "doctest.h"
#include "jsonReader.hpp"
#include "turnGeometry.hpp"
#include "../repoFiles.hpp"

using namespace stencil::core;

// The image turn against common/fixtures/geometry/turn.json, the corpus the browser's
// turnGeometry.js (browser/tests/core/parse/turnGeometry.test.js) walks too.

namespace {
  const json::Value& corpus() {
    static const json::ReadResult r =
        json::readJson(repoFiles::read(repoFiles::root() / "common" / "fixtures" / "geometry" / "turn.json"));
    return r.value;
  }
  double num(const json::Value& v, const char* k) { return v.get(k)->number; }
  Turn turnOf(const json::Value& v) { return Turn{num(v, "degrees"), num(v, "dx"), num(v, "dy")}; }
  bool same(const Turn& a, const json::Value& e) {
    const Turn b = turnOf(e);
    return std::fabs(a.degrees - b.degrees) < 1e-6 && std::fabs(a.dx - b.dx) < 1e-6 && std::fabs(a.dy - b.dy) < 1e-6;
  }
  const std::vector<json::Value>& cases(const char* k) { return corpus().get(k)->items; }
}

TEST_CASE("turn corpus: normalize, compose about a pivot, quarter, mirror, source") {
  REQUIRE(corpus().get("about"));
  for (const auto& c : cases("normalize")) CHECK(normalizeDegrees(c.items[0].number) == doctest::Approx(c.items[1].number));
  for (const auto& c : cases("about")) {
    const json::Value& p = *c.get("pivot");
    CHECK(same(turnAbout(turnOf(*c.get("turn")), num(c, "degrees"), num(p, "x"), num(p, "y"), num(c, "w"), num(c, "h")),
               *c.get("expect")));
  }
  for (const auto& c : cases("quarter")) CHECK(same(turnQuarter(turnOf(*c.get("turn")), c.get("clockwise")->flag), *c.get("expect")));
  for (const auto& c : cases("mirror")) CHECK(same(turnMirror(turnOf(*c.get("turn"))), *c.get("expect")));
  for (const auto& c : cases("source")) {
    const Point s = turnSource(turnOf(*c.get("turn")), num(c, "x"), num(c, "y"), num(c, "w"), num(c, "h"));
    CHECK(s.x == doctest::Approx(num(*c.get("expect"), "x")).epsilon(1e-9));
    CHECK(s.y == doctest::Approx(num(*c.get("expect"), "y")).epsilon(1e-9));
  }
}

TEST_CASE("turn corpus: an edit stops where a line point meets the edge, lines and turn together") {
  for (const auto& c : cases("edit")) {
    Lines lines(1);
    for (const auto& p : c.get("points")->items) lines[0].points.push_back(Point{num(p, "x"), num(p, "y")});
    Turn t = turnOf(*c.get("turn"));
    const json::Value& pv = *c.get("pivot");
    const double got = turnEdit(lines, t, num(c, "degrees"), num(pv, "x"), num(pv, "y"), num(c, "w"), num(c, "h"));
    CHECK(got == doctest::Approx(num(c, "expectDegrees")).epsilon(1e-9));
    CHECK(same(t, *c.get("expectTurn")));
    const auto& want = c.get("expectPoints")->items;
    REQUIRE(want.size() == lines[0].points.size());
    for (std::size_t i = 0; i < want.size(); ++i) {
      CHECK(lines[0].points[i].x == doctest::Approx(num(want[i], "x")).epsilon(1e-9));
      CHECK(lines[0].points[i].y == doctest::Approx(num(want[i], "y")).epsilon(1e-9));
    }
  }
}

TEST_CASE("turn corpus: one line turns alone, about its centre when no pivot is given") {
  for (const auto& c : cases("line")) {
    Line line;
    for (const auto& p : c.get("points")->items) line.points.push_back(Point{num(p, "x"), num(p, "y")});
    const json::Value& pv = *c.get("pivot");
    const std::optional<Point> at = pv.get("x") ? std::optional(Point{num(pv, "x"), num(pv, "y")}) : std::nullopt;
    const double got = rotateLineEdit(line.points, num(c, "degrees"), at, num(c, "w"), num(c, "h"));
    CHECK(got == doctest::Approx(num(c, "expectDegrees")).epsilon(1e-9));
    const auto& want = c.get("expectPoints")->items;
    for (std::size_t i = 0; i < want.size(); ++i) {
      CHECK(std::abs(line.points[i].x - num(want[i], "x")) < 1e-6);
      CHECK(std::abs(line.points[i].y - num(want[i], "y")) < 1e-6);
    }
  }
}

TEST_CASE("a script's line counts from 1, or back from -1") {
  CHECK(lineIndexOf(1, 3) == 0u);
  CHECK(lineIndexOf(-1, 3) == 2u);
  CHECK(lineIndexOf(-3, 3) == 0u);
  for (const int n : {0, 4, -4}) CHECK_FALSE(lineIndexOf(n, 3).has_value());
  CHECK_FALSE(lineIndexOf(-1, 0).has_value());
}

TEST_CASE("a turn is none only when every part is") {
  CHECK_FALSE(isTurned(Turn{}));
  CHECK(isTurned(Turn{0, 0, 0.5}));
  CHECK(isTurned(Turn{-3, 0, 0}));
  CHECK(normalizeDegrees(1.0 / 0.0) == 0.0);
}

TEST_CASE("an edit about a non-finite pivot turns nothing") {
  Lines lines(1);
  lines[0].points = {{10, 10}};
  Turn t{};
  CHECK(turnEdit(lines, t, 10, std::nan(""), 5, 100, 80) == 0.0);
  CHECK(lines[0].points[0].x == 10.0);
  CHECK(t.dx == 0.0);
}
