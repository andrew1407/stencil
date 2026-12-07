#pragma once
// The creed skin's pure rules over its table (config.hpp): the page's rising mote sheet as discs in a seamless tile,
// the picture's sea of motes in perspective, its haze and bokeh, and a sine as polyline points, in pixels, every
// scatter seeded. Twin of browser/js/ui/creed/rules.js, value for value (each number rounded to 2 places as its round2).
#include "config.hpp"

#include <QPointF>
#include <QString>
#include <QVector>

namespace stencil::support {

  struct CrDisc { double x = 0, y = 0, r = 0, alpha = 0; };
  struct CrMote { double x = 0, y = 0, r = 0, alpha = 0; QString color; double t = 0; };

  // A stable 0–1 noise per index (browser rules.js noise: genie hash(i + 1, salt)).
  double creedNoise(int i, double salt);
  // A sheet's discs in its tile, each near an edge repeated across it so the tile wraps without a seam.
  QVector<CrDisc> sheetDiscs(const CrSheet& spec);
  // A sine `amplitude` px high round `mid`, two `tile` px wavelengths long from `phase`.
  QVector<QPointF> wavePoints(double tile, double mid, double amplitude, double phase = 0, int steps = 48);
  // The sea: motes on a ground plane log-spread in depth, projected towards the horizon, far ones first.
  QVector<CrMote> seaMotes(int w, int h);
  QVector<CrDisc> hazeBlobs(int w, int h);
  QVector<CrDisc> bokehDiscs(int w, int h);

}  // namespace stencil::support
