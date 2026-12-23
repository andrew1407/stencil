#include "turnGeometry.hpp"
#include "pointMath.hpp"
#include <cmath>

namespace stencil::core {

  namespace {
    constexpr double PI = 3.14159265358979323846;
    constexpr double TURN_EPS = 1e-9;   // degrees or px below which a turn is none
    double radians(double degrees) { return degrees * PI / 180.0; }
    double tidy(double v) { return std::fabs(v) < TURN_EPS ? 0.0 : v; }
  }

  bool isTurned(const Turn& t) {
    return std::fabs(t.degrees) >= TURN_EPS || std::fabs(t.dx) >= TURN_EPS || std::fabs(t.dy) >= TURN_EPS;
  }

  double normalizeDegrees(double degrees) {
    if (!std::isfinite(degrees)) return 0.0;
    double d = std::fmod(degrees, 360.0);
    if (d <= -180.0) d += 360.0;
    else if (d > 180.0) d -= 360.0;
    return tidy(d);
  }

  // R(t + a) about p: d' = R(a) (c + d - p) + p - c.
  Turn turnAbout(const Turn& t, double degrees, double px, double py, double w, double h) {
    const double a = radians(degrees);
    const double cos = std::cos(a), sin = std::sin(a);
    const double cx = w / 2.0, cy = h / 2.0;
    const double vx = cx + t.dx - px, vy = cy + t.dy - py;
    return Turn{normalizeDegrees(t.degrees + degrees), tidy(vx * cos - vy * sin + px - cx),
                tidy(vx * sin + vy * cos + py - cy)};
  }

  // A quarter turn commutes with R, so only the shift turns with the picture.
  Turn turnQuarter(const Turn& t, bool clockwise) {
    return clockwise ? Turn{t.degrees, tidy(-t.dy), t.dx} : Turn{t.degrees, t.dy, tidy(-t.dx)};
  }

  // A mirror conjugates R(a) into R(-a).
  Turn turnMirror(const Turn& t) { return Turn{normalizeDegrees(-t.degrees), tidy(-t.dx), t.dy}; }

  Point turnSource(const Turn& t, double x, double y, double w, double h) {
    const double a = radians(t.degrees);
    const double cos = std::cos(a), sin = std::sin(a);
    const double cx = w / 2.0, cy = h / 2.0;
    const double vx = x - cx - t.dx, vy = y - cy - t.dy;
    return Point{vx * cos + vy * sin + cx, -vx * sin + vy * cos + cy};
  }

  double turnEdit(Lines& lines, Turn& t, double degrees, double px, double py, double w, double h) {
    if (!std::isfinite(degrees) || degrees == 0.0 || !std::isfinite(px) || !std::isfinite(py)) return 0.0;
    std::vector<Point> all;
    for (const Line& l : lines) all.insert(all.end(), l.points.begin(), l.points.end());
    const double rad = radians(degrees);
    const double clamped = clampRotation(all, px, py, rad, w, h);
    const double allowed = clamped == rad ? degrees : clamped * 180.0 / PI;  // unclamped: exact
    if (allowed == 0.0) return 0.0;
    for (Line& l : lines) rotatePoints(l.points, px, py, radians(allowed));
    t = turnAbout(t, allowed, px, py, w, h);
    return allowed;
  }

  double rotateLineEdit(std::vector<Point>& points, double degrees, const std::optional<Point>& at, double w,
                        double h) {
    const Point pivot = at ? *at : boundingBoxCenter(points);
    Lines one(1);
    one[0].points.swap(points);
    Turn none;
    const double applied = turnEdit(one, none, degrees, pivot.x, pivot.y, w, h);
    points.swap(one[0].points);
    return applied;
  }

  std::optional<std::size_t> lineIndexOf(int n, std::size_t count) {
    const long long total = static_cast<long long>(count);
    if (n == 0 || n > total || n < -total) return std::nullopt;
    return static_cast<std::size_t>(n > 0 ? n - 1 : total + n);
  }

}
