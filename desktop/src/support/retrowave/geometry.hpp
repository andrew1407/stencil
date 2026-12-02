#pragma once
// The pure rules over the retrowave picture (common/config/retrowave.json `image`): its stars, sun slits, wireframe
// ridges, palms, floor grid and edge triangles in pixels, and the word's lines. Twin of browser/js/ui/retrowave/rules.js,
// value for value (every coordinate rounded to hundredths as its round2).
#include "config.hpp"

#include <QPointF>
#include <QVector>

namespace stencil::support {

  struct RwStar { double x, y, r, alpha; };
  struct RwSun { double cx, cy, r; };
  struct RwBand { double y, h; };
  struct RwWire { QVector<QPointF> outline, peaks; QVector<std::pair<QPointF, QPointF>> wires; double base = 0; };
  struct RwPalmShape { QVector<QPointF> trunk; QVector<QVector<QPointF>> leaves; QPointF crown; };
  struct RwRay { double x0, y0, x1, y1; bool center; };
  struct RwFloor { QVector<double> ys; QVector<RwRay> rays; };

  // A stable 0–1 noise per index: every paint scatters the same sky (browser rules.js noise).
  double rwNoise(int i, double salt);
  double rwHorizonY(double h);
  QVector<RwStar> rwStars(double w, double h);
  RwSun rwSun(double w, double h);
  // The slits across the sun's foot, each one thicker than the last.
  QVector<RwBand> rwSunBands(double w, double h);
  // A ridge as low-poly wireframe down to its base: the outline, the crest and the struts.
  RwWire rwRidgeWire(const QVector<QPointF>& ridge, double w, double h);
  RwPalmShape rwPalm(const RwPalm& palm, double w, double h);
  // Rows easing toward the horizon and rays out of the vanishing point, the middle ones marked `center`.
  RwFloor rwFloor(double w, double h);
  QVector<QVector<QPointF>> rwTriangles(double w, double h);
  // STENCIL as closed, locked, neon-filled lines across the top of a w×h image.
  QVector<WordLine> retrowaveWordLines(int w, int h);

}  // namespace stencil::support
