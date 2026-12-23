// The image turn over both extern "C" ABIs, included at the end of abi/shared.inc. A turn
// crosses as t[3] = {degrees, dx, dy} (geometry/turnGeometry.hpp), out[3] the same shape.

void STENCIL_ABI(turnAbout, turnAbout)(const double* t, double by, double px, double py, double w,
                                       double h, double* out) {
  if (!t || !out) return;
  abi::writeTurn(turnAbout(abi::toTurn(t), by, px, py, w, h), out);
}

void STENCIL_ABI(turnQuarter, turnQuarter)(const double* t, int clockwise, double* out) {
  if (!t || !out) return;
  abi::writeTurn(turnQuarter(abi::toTurn(t), clockwise != 0), out);
}

void STENCIL_ABI(turnMirror, turnMirror)(const double* t, double* out) {
  if (!t || !out) return;
  abi::writeTurn(turnMirror(abi::toTurn(t)), out);
}

// The flat [x0,y0,…] points of every line turned in place, t updated; the degrees applied.
double STENCIL_ABI(turnEdit, turnEdit)(double* pts, int count, double* t, double by, double px,
                                      double py, double w, double h) {
  if (!t) return 0.0;
  Lines lines(1);
  if (pts && count > 0) lines[0].points = abi::toPoints(pts, count);
  Turn turn = abi::toTurn(t);
  const double applied = turnEdit(lines, turn, by, px, py, w, h);
  for (int i = 0; pts && i < count; ++i) {
    pts[2 * i] = lines[0].points[i].x;
    pts[2 * i + 1] = lines[0].points[i].y;
  }
  abi::writeTurn(turn, t);
  return applied;
}

// One line's flat points turned in place about pivot[2], its bbox centre when null; the degrees applied.
double STENCIL_ABI(rotateLine, rotateLine)(double* pts, int count, double by, const double* pivot,
                                          double w, double h) {
  if (!pts || count <= 0) return 0.0;
  std::vector<Point> points = abi::toPoints(pts, count);
  const std::optional<Point> at = pivot ? std::optional(Point{pivot[0], pivot[1]}) : std::nullopt;
  const double applied = rotateLineEdit(points, by, at, w, h);
  for (int i = 0; i < count; ++i) {
    pts[2 * i] = points[i].x;
    pts[2 * i + 1] = points[i].y;
  }
  return applied;
}

void STENCIL_ABI(turnImageRows, turnImageRows)(const std::uint8_t* src, int w, int h, const double* t,
                                               std::uint8_t* dst, int y0, int y1) {
  if (!t) return;
  turnImageRows(src, w, h, abi::toTurn(t), dst, y0, y1);
}
