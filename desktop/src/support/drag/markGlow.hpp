#pragma once
// The glow a dragged mark sheds along its own drawn edge: css `drop-shadow(0 0 <blur> <colour>)`.
// Browser twin: the .icon-drag-ghost filter (css icon/drag.css).

#include <QColor>
#include <QPixmap>

namespace stencil::support {
  QPixmap markGlow(const QPixmap& face, const QColor& colour, double blur, int pad);
}
