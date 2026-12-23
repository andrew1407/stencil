#pragma once
#include "models.hpp"
#include <cstddef>
#include <optional>
#include <vector>

// The image turn: a rigid motion of the shown (cropped) picture, applied after the crop, kept at
// the crop's size. JS twin browser/js/core/parse/turnGeometry.js; corpus common/fixtures/geometry/turn.json.
namespace stencil::core {

  // Shown point = R(degrees) * (source - c) + c + (dx, dy), c the picture's centre; degrees
  // clockwise on screen (y down), in (-180, 180].
  struct Turn {
    double degrees = 0.0;
    double dx = 0.0;
    double dy = 0.0;
  };

  bool isTurned(const Turn& t);

  // Into (-180, 180]; a non-finite angle is 0.
  double normalizeDegrees(double degrees);

  // `t` followed by `degrees` about the shown point (px, py) of a w x h picture.
  Turn turnAbout(const Turn& t, double degrees, double px, double py, double w, double h);

  // The same turn after a quarter turn or a left-right flip of the whole picture.
  Turn turnQuarter(const Turn& t, bool clockwise);
  Turn turnMirror(const Turn& t);

  // The source point a shown point (x, y) samples: the inverse motion.
  Point turnSource(const Turn& t, double x, double y, double w, double h);

  // One turn edit: the angle stopped where an in-bounds line point would leave w x h
  // (clampRotation), then the lines and `t` turned by it. Returns the degrees applied.
  double turnEdit(Lines& lines, Turn& t, double degrees, double px, double py, double w, double h);

  // One line turned alone about `at`, its bounding-box centre when absent, stopped at the edge as
  // turnEdit stops. Returns the degrees applied.
  double rotateLineEdit(std::vector<Point>& points, double degrees, const std::optional<Point>& at, double w,
                        double h);

  // The 0-based index of a script's line `n` — 1 the first, -1 the last — or nothing past `count`.
  std::optional<std::size_t> lineIndexOf(int n, std::size_t count);

}
