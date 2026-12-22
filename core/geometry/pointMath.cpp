#include "pointMath.hpp"
#include <algorithm>
#include <cmath>

namespace stencil::core {

  // t clamped to [0, 1]: distance to the segment, not the infinite line.
  double distToSegment(double px, double py, const Point& a, const Point& b) {
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double lenSq = dx * dx + dy * dy;
    if (lenSq == 0.0) return std::hypot(px - a.x, py - a.y);
    double t = ((px - a.x) * dx + (py - a.y) * dy) / lenSq;
    t = std::max(0.0, std::min(1.0, t));
    return std::hypot(px - (a.x + t * dx), py - (a.y + t * dy));
  }

  double distToSegmentSq(double px, double py, const Point& a, const Point& b) {
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double lenSq = dx * dx + dy * dy;
    double ex = px - a.x, ey = py - a.y;
    if (lenSq != 0.0) {
      const double t = std::max(0.0, std::min(1.0, (ex * dx + ey * dy) / lenSq));
      ex = px - (a.x + t * dx);
      ey = py - (a.y + t * dy);
    }
    return ex * ex + ey * ey;
  }

  void rotatePoints(std::vector<Point>& points, double cx, double cy,
                    double angle) {
    const double cos = std::cos(angle);
    const double sin = std::sin(angle);
    for (Point& p : points) {
      const double dx = p.x - cx;
      const double dy = p.y - cy;
      p.x = cx + dx * cos - dy * sin;
      p.y = cy + dx * sin + dy * cos;
    }
  }

  namespace {
    constexpr double EDGE_EPS = 1e-6;          // image px of float slack at the edge
    constexpr double SWEEP_STEP = 0.0174532925199432957692;   // 1° in radians
    constexpr int BISECT_STEPS = 40;
    constexpr double FULL_TURN = 6.28318530717958647692;

    bool inBounds(double x, double y, double w, double h) {
      return x >= -EDGE_EPS && x <= w + EDGE_EPS && y >= -EDGE_EPS && y <= h + EDGE_EPS;
    }

    bool staysInside(const std::vector<Point>& points, double cx, double cy, double angle,
                     double w, double h) {
      const double cos = std::cos(angle);
      const double sin = std::sin(angle);
      for (const Point& p : points) {
        if (!inBounds(p.x, p.y, w, h)) continue;
        const double dx = p.x - cx;
        const double dy = p.y - cy;
        if (!inBounds(cx + dx * cos - dy * sin, cy + dx * sin + dy * cos, w, h)) return false;
      }
      return true;
    }
  }

  double clampRotation(const std::vector<Point>& points, double cx, double cy, double angle,
                       double w, double h) {
    if (!(w > 0.0) || !(h > 0.0) || !std::isfinite(angle) || angle == 0.0) return angle;
    // Rotation is periodic: a point that leaves does so within the first full turn.
    const double sweep = std::fabs(angle) > FULL_TURN ? std::copysign(FULL_TURN, angle) : angle;
    const int n = std::max(1, static_cast<int>(std::ceil(std::fabs(sweep) / SWEEP_STEP)));
    for (int k = 1; k <= n; ++k) {
      double hi = sweep * k / n;
      if (staysInside(points, cx, cy, hi, w, h)) continue;
      double lo = sweep * (k - 1) / n;
      for (int i = 0; i < BISECT_STEPS; ++i) {
        const double mid = (lo + hi) / 2.0;
        if (staysInside(points, cx, cy, mid, w, h)) lo = mid;
        else hi = mid;
      }
      return lo;
    }
    return angle;
  }

  void flipPoints(std::vector<Point>& points, bool horizontal, double cx,
                  double cy) {
    for (Point& p : points) {
      if (horizontal)
        p.x = 2.0 * cx - p.x;
      else
        p.y = 2.0 * cy - p.y;
    }
  }

  Point boundingBoxCenter(const std::vector<Point>& points) {
    if (points.empty()) return Point{0.0, 0.0};
    double minX = points[0].x, maxX = points[0].x;
    double minY = points[0].y, maxY = points[0].y;
    for (const Point& p : points) {
      minX = std::min(minX, p.x);
      maxX = std::max(maxX, p.x);
      minY = std::min(minY, p.y);
      maxY = std::max(maxY, p.y);
    }
    return Point{(minX + maxX) / 2.0, (minY + maxY) / 2.0};
  }

}
