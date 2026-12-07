#pragma once
// The creed page's sky behind the editor (browser css/creed/ground.css, js/ui/creed/sky.js), back to front: the
// body's sea gradient, the sea of light (sea.hpp), the fog sliding right one 480 px tile in 52 s, the horizon's haze
// and vignette, then far and near motes rising one tile a loop (880 px in 80 s, 1320 px in 64 s), swaying. At 0 ms
// every layer stands still, as under no motion.
#include "inks.hpp"

#include <QPainter>
#include <QPixmap>
#include <QRect>

namespace stencil::support {

  // The whole sky over `area` at `ms` on the clock, painted within `clip`.
  void paintCreedSky(QPainter& p, const QRect& area, const QRect& clip, const CreedTokens& t, qint64 ms);
  // A rising sheet's offset at `ms`: one tile up a loop, swaying `sway` px a quarter out (keyframes 0, ±sway, 0, ∓sway).
  QPointF creedRise(qint64 ms, double loopMs, double tile, double sway);
  // The sheet's tile (common/config/creed.json motes.drift) in `color`, its discs blurred: cached per colour and side.
  const QPixmap& creedMoteSheet(const QColor& color, int side);
  // The sea layers the sky keeps (one per colour set): a test that the cache stays bounded counts them.
  int creedSeaCount();
  // The sea layer and its sprites let go, as the skin leaves.
  void releaseCreedSea();

}  // namespace stencil::support
