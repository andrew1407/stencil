#pragma once
#include "models.hpp"
#include <vector>

// Pure point/segment maths, no hit-test policy. Port of the geometry helpers in
// browser/js/utils/geometry.js and the transforms in core/line/transforms.js.
namespace stencil::core {

  // Port of browser/js/utils/geometry.js `distToSegment`.
  double distToSegment(double px, double py, const Point& a, const Point& b);

  // Its square, with no root: the hit tests compare it against a squared radius.
  // Port of browser/js/utils/geometry.js `distToSegmentSq`.
  double distToSegmentSq(double px, double py, const Point& a, const Point& b);

  // In place about (cx, cy), `angle` in radians. Port of line/transforms.js rotatePointsAbout.
  void rotatePoints(std::vector<Point>& points, double cx, double cy,
                    double angle);

  // The part of `angle` (same sign) that sweeps no point from inside [0, w] x [0, h] out of it;
  // points already outside are not held. Port of line/transforms.js clampRotationAngle.
  double clampRotation(const std::vector<Point>& points, double cx, double cy, double angle,
                       double w, double h);

  // In place about (cx, cy); horizontal reflects x, else y. Port of flipPointsAbout.
  void flipPoints(std::vector<Point>& points, bool horizontal, double cx,
                  double cy);

  // Port of line/transforms.js bboxCenterOf; {0,0} for an empty list.
  Point boundingBoxCenter(const std::vector<Point>& points);

}
