#pragma once
// The editor's ground under the destiny skin (browser css/destiny/ground.css): a charcoal night sunk in the accent, two
// sheets of fractal smoke drifting right, each one tile a loop (420 px in 38 s, 760 px in 64 s), under a vignette;
// and a panel — the toolbar box, the canvas, the points panel, a window — in its rule with pale 10 px corner ticks.
#include "inks.hpp"

#include <QImage>
#include <QPainter>
#include <QRect>

namespace stencil::support {

  // The ground over `area`, its smoke at `ms` on the drift (0 holds it still), painted only within `clip`.
  void paintDestinyGround(QPainter& p, const QRect& area, const QRect& clip, const DestinyTokens& t, bool dark, qint64 ms);
  // The smoke's tile (support/haze/noise.hpp) on its face: pale grey by night, a grey haze by day; computed once per face.
  const QImage& destinySmokeTile(bool dark);
  // How far each sheet has drifted at `ms`, px: the near one, then the far.
  QPointF destinySmokeDrift(qint64 ms);
  // A panel's fill, its inner black ring, the rule and the ticks round `box`.
  void paintDestinyPanel(QPainter& p, const QRect& box, const DestinyTokens& t);
  // The pale L at each corner of `box` (tokens.css --ds-ticks), `ink` 1 px wide and 10 px long.
  void paintDestinyTicks(QPainter& p, const QRect& box, const QColor& ink);

}  // namespace stencil::support
