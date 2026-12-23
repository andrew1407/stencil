#include "doctest.h"
#include "cliApi.h"

#include <cmath>
#include <string>
#include <cstdint>
#include <vector>

// The image turn over the C ABI (abi/turnShared.inc): the shapes the CLI and pystencil marshal.

TEST_CASE("stencil_cli_turnAbout / Quarter / Mirror carry a turn as {degrees, dx, dy}") {
  const double none[3] = {0, 0, 0};
  double out[3] = {};
  stencil_cli_turnAbout(none, -90, 0, 0, 100, 80, out);
  CHECK(out[0] == doctest::Approx(-90));
  CHECK(out[1] == doctest::Approx(-10));
  CHECK(out[2] == doctest::Approx(-90));
  const double t[3] = {12, 3, -4};
  stencil_cli_turnQuarter(t, 1, out);
  CHECK((out[0] == 12 && out[1] == 4 && out[2] == 3));
  stencil_cli_turnMirror(t, out);
  CHECK((out[0] == -12 && out[1] == -3 && out[2] == -4));
}

TEST_CASE("stencil_cli_turnEdit turns the flat points and the turn in place, stopped at the edge") {
  double pts[] = {50, 40, 90, 40};
  double t[3] = {0, 0, 0};
  const double applied = stencil_cli_turnEdit(pts, 2, t, 45, 50, 40, 100, 60);
  CHECK(applied == doctest::Approx(30).epsilon(1e-6));
  CHECK(t[0] == doctest::Approx(applied));
  CHECK(pts[3] == doctest::Approx(60).epsilon(1e-6));
  CHECK(stencil_cli_turnEdit(nullptr, 0, t, 10, 0, 0, 100, 60) == doctest::Approx(10));
}

TEST_CASE("stencil_cli_turnImageRows fills its rows, transparent where the source is not") {
  std::vector<std::uint8_t> src(4 * 4 * 4, 255), dst(src.size(), 7);
  const double shift[3] = {0, 2, 0};
  stencil_cli_turnImageRows(src.data(), 4, 4, shift, dst.data(), 0, 4);
  CHECK(dst[3] == 0);
  CHECK(dst[(0 * 4 + 3) * 4 + 3] == 255);
}

TEST_CASE("a tilt resolves to its degrees and a pivot, the centre without an at") {
  const std::string src = "@tilt 7.5\n@tilt -30 at (10%, 20)\n";
  const int h = stencil_cli_scriptParse(src.data(), static_cast<int>(src.size()));
  double out[4];
  REQUIRE(stencil_cli_scriptOpResolve(h, 0, 200, 100, 37.795, 37.795, out, 4) == 3);
  CHECK(out[0] == doctest::Approx(7.5));
  CHECK(out[1] == doctest::Approx(100));
  CHECK(out[2] == doctest::Approx(50));
  REQUIRE(stencil_cli_scriptOpResolve(h, 1, 200, 100, 37.795, 37.795, out, 4) == 3);
  CHECK(out[0] == doctest::Approx(-30));
  CHECK(out[1] == doctest::Approx(20));
  CHECK(out[2] == doctest::Approx(20));
  CHECK(stencil_cli_scriptOpResolve(h, 0, 200, 100, 37.795, 37.795, out, 2) == -2);
  stencil_cli_scriptDestroy(h);
}

TEST_CASE("stencil_cli_rotateLine turns one line about its centre or the pivot, stopped at the edge") {
  double pts[] = {20, 20, 40, 20};
  CHECK(stencil_cli_rotateLine(pts, 2, 90, nullptr, 100, 60) == doctest::Approx(90));
  CHECK((pts[0] == doctest::Approx(30) && pts[1] == doctest::Approx(10)));
  CHECK((pts[2] == doctest::Approx(30) && pts[3] == doctest::Approx(30)));
  double edge[] = {50, 40, 90, 40};
  const double pivot[2] = {50, 40};
  CHECK(stencil_cli_rotateLine(edge, 2, 45, pivot, 100, 60) == doctest::Approx(30).epsilon(1e-6));
  CHECK(edge[3] == doctest::Approx(60).epsilon(1e-6));
  CHECK(stencil_cli_rotateLine(nullptr, 0, 45, pivot, 100, 60) == 0);
}

TEST_CASE("a rotate-line resolves to its line and degrees, and the pivot when it names one") {
  const std::string src = "@rotate-line 1 30\n@rotate-line -1 90 at (10%, 20)\n";
  const int h = stencil_cli_scriptParse(src.data(), static_cast<int>(src.size()));
  double out[4];
  REQUIRE(stencil_cli_scriptOpResolve(h, 0, 200, 100, 37.795, 37.795, out, 4) == 2);
  CHECK((out[0] == 1 && out[1] == 30));
  REQUIRE(stencil_cli_scriptOpResolve(h, 1, 200, 100, 37.795, 37.795, out, 4) == 4);
  CHECK((out[0] == -1 && out[1] == 90));
  CHECK((out[2] == doctest::Approx(20) && out[3] == doctest::Approx(20)));
  CHECK(stencil_cli_scriptOpResolve(h, 0, 200, 100, 37.795, 37.795, out, 3) == -2);
  stencil_cli_scriptDestroy(h);
}
