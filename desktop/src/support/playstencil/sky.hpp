#pragma once
// The playstencil page behind the editor (browser css/playstencil/ground.css, js/ui/playstencil/sky.js), back to front:
// the body's wash in the accent's hue, the sheen, then the wave's ribbons and sparkles (wave.hpp) at the clock's time; and
// the panels' glass. At 0 ms the wave stands still, as under no motion.
#include "inks.hpp"

#include <QLinearGradient>
#include <QPainter>
#include <QRect>

namespace stencil::support {

  // linear-gradient(`deg`, …) over `r`: the line through its centre, long enough to reach both far corners.
  QLinearGradient cssLinear(const QRectF& r, double deg);
  // radial-gradient(ellipse rx ry at c, inner until `from`, outer from `to`) over `clip`.
  void cssEllipse(QPainter& p, const QRect& clip, const QPointF& c, double rx, double ry, const QColor& inner, double from,
                  const QColor& outer, double to);
  // The whole sky over `area` (the window, in the painter's coordinates) at `ms` on the clock, painted within `clip`.
  void paintPlayStencilSky(QPainter& p, const QRect& area, const QRect& clip, const PsTokens& t, qint64 ms, qreal dpr);
  // The rows of a window `area` big the wave covers at `t` s, its glow and sparkles too: a frame changes this and the last.
  QRect playStencilWaveBand(const QSize& area, double t);
  // ground.css: faint white glass in a thin white rule, rounded 12px, a white rim along its top, a soft shadow round it.
  void paintPlayStencilGlass(QPainter& p, const QRect& box, const PsTokens& t);
  // The wave layers kept (one a size and a moment): a test that the cache stays bounded counts them.
  int playStencilWaveCount();
  void releasePlayStencilWave();

}  // namespace stencil::support
