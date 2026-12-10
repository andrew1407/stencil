#pragma once
// The playstencil skin's pure rules over its table (config.hpp): the wave ribbons' strands and the sparkles posed at a
// time in seconds on a w×h window, every scatter seeded; a frame is a function of time alone. Twin of
// browser/js/ui/playstencil/rules.js, value for value (each number rounded to 2 places as its round2).
#include "config.hpp"

#include <QPointF>
#include <QVector>

namespace stencil::support {

  struct PsSparkleSeed { double u = 0, dy = 0, r = 0, hz = 0, phase = 0; };
  struct PsSparkle { double x = 0, y = 0, r = 0, alpha = 0; };

  // A ribbon's centre line at `u` (0–1 across the window) and `t` s, as a share of the height.
  double psCentreAt(const PsRibbon& ribbon, double u, double t);
  // How far its strands open at `u`, `t`: a share of the height between its spreadShare bounds.
  double psSpreadAt(const PsRibbon& ribbon, double u, double t);
  // Strand `i` at `u`, `t` as a share: each turns round the centre a little behind the one before, so they cross.
  double psStrandAt(const PsRibbon& ribbon, int i, double u, double t);
  // One strand as `steps + 1` px points across a w×h window.
  QVector<QPointF> psStrandPoints(const PsRibbon& ribbon, int i, double t, int w, int h, int steps);
  // The sparkles' seeds: a place along the width, an offset round the main ribbon, a size, a twinkle rate and phase.
  QVector<PsSparkleSeed> psSparkleSeeds(const PsSparkles& spec);
  // One sparkle at `t` s on a w×h window: sliding along the main ribbon and wrapping, twinkling in alpha.
  PsSparkle psSparkleAt(const PsSparkleSeed& s, double t, int w, int h, const PsSparkles& spec, const PsRibbon& ribbon);

}  // namespace stencil::support
