#pragma once
// The feelstencil page behind the editor (browser css/feelstencil/ground.css, js/ui/feelstencil/sky.js), back to front:
// the grey studio (its ceiling dark over a bright horizon band; the dark face a black room round a grey glow), the floor's
// spotlight breathing every 9 s, and a band of light sweeping across every 22 s; and the panels' square sheets.
#include "inks.hpp"

#include <QPainter>
#include <QRect>

namespace stencil::support {

  inline constexpr int FL_BREATHE_MS = 9000;   // ground.css fl-breathe
  inline constexpr int FL_SWEEP_MS = 22000;    // ground.css fl-sweep

  // The whole page over `area` (the window, in the painter's coordinates) at `ms` on the clock, painted within `clip`.
  void paintFeelStencilSky(QPainter& p, const QRect& area, const QRect& clip, const FlTokens& t, qint64 ms);
  // ground.css: the sheet in a 1px rule, square, a soft shadow under it.
  void paintFeelStencilSheet(QPainter& p, const QRect& box, const FlTokens& t);
  // fl-breathe at `ms`: 0 at rest (opacity .75, scale 1), 1 at its height (opacity 1, scale 1.06), eased.
  double flBreath(qint64 ms);

}  // namespace stencil::support
