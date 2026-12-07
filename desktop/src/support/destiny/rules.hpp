#pragma once
// The destiny picture's pure rules (common/config/destiny.json `image`): the burst's embers, the fire triangle and the
// swirl inside it, in pixels of a w×h picture, every scatter seeded. Twin of browser/js/ui/destiny/rules.js, value for
// value (each number rounded to 2 places as its round2).
#include <QPointF>
#include <QString>
#include <QVector>

namespace stencil::support {

  // A glowing ellipse at (x, y), `len` along its heading `rot` (radians) and `wid` across.
  struct Ember { double x = 0, y = 0, len = 0, wid = 0, rot = 0, alpha = 0; QString color; };

  // The triangle pointing up round the burst's centre: its outer and inner corners, the band between them.
  struct SigilTriangle { double cx = 0, cy = 0, R = 0; QVector<QPointF> outer, inner; };

  // A stable 0–1 noise per index (browser rules.js noise: genie hash(i + 1, salt)).
  double destinyNoise(int i, double salt);
  QVector<Ember> burstEmbers(int w, int h);
  SigilTriangle sigilTriangle(int w, int h);
  QVector<Ember> swirlEmbers(int w, int h);

}  // namespace stencil::support
