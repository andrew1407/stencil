#pragma once
// The mark of a skin whose glow breathes under the pointer (browser css/destiny/ground.css ds-orb-breathe, css/creed/
// ground.css cr-sync-breathe): at rest on a dark drop-shadow; hovered it grows over its 0.25s ease-out while its glow
// swells from a faint narrow ring to a full wide one and back on the loop. Blurs are CSS lengths, a Gaussian of blur / 2.
#include <QColor>
#include <QPixmap>
#include <QPointF>
#include <QSizeF>

class QPainter;

namespace stencil::support {

  struct MarkBreath {
    QColor rest;          // the resting drop-shadow, `restDy` px down
    double restBlur = 0, restDy = 2;
    QColor lo, hi;        // the glow at the breath's ends (0%/100% and 50%)
    double loBlur = 0, hiBlur = 0;
    double grow = 1;      // the hovered scale
  };

  // `rise` the hover transition's progress (0 at rest), `breath` the loop's 0 → 1 → 0 swell.
  void paintBreathingMark(QPainter& p, const QPixmap& pm, const QPointF& centre, const QSizeF& size, double rise,
                          double breath, const MarkBreath& look);

}  // namespace stencil::support
