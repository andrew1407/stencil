#pragma once
// The shape a drop target is drawn with, read off its own paint, so a drag's ring traces the body each skin gives the
// control (browser: box-shadow hugs the border box and follows its border-radius). Twin: css icon/drag.css.

#include <QMarginsF>

class QWidget;

namespace stencil::support {
  struct TargetShape {
    QMarginsF inset;   // px from the target's rect in to its drawn body
    double radius;     // px, the body's corner: 0 square
  };
  // A check or radio is its whole label at 6px; where the target paints no body to trace, its rect at `fallback`.
  TargetShape targetShape(QWidget* target, double fallback);
}
