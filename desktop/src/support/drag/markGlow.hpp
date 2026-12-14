#pragma once
// The glow a dragged mark sheds along its own drawn edge: css `drop-shadow(0 0 <blur> <colour>)`.
// Browser twin: the .icon-drag-ghost filter (css icon/drag.css).

#include <QColor>
#include <QPixmap>

namespace stencil::support {
  QPixmap markGlow(const QPixmap& face, const QColor& colour, double blur, int pad);

  // A lifted control lit (browser drag/look/wear.js lightGhost, LIT): its face 24% toward `accent`, its glyph — what
  // differs from the face, inside its rim — a hot core of 35% `accent` on white, glowing 2px and 6px in the accent.
  struct LitGhost {
    QPixmap face, glyph;         // the tinted face; the core glyph alone, over the glows
    QPixmap glowNear, glowFar;   // `pad` px wider on every side; null with no glyph found
  };
  LitGhost lightGhost(const QPixmap& face, const QColor& accent, int pad);
}
