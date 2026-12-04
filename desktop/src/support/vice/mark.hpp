#pragma once
// The vice skin's mark under the pointer (browser css/vice/ground.css .app-logo-wrap.logo-hover .app-logo): tipped
// rotate(-6deg) and grown scale(1.1), on a hard black drop-shadow(2px 2px 0) inside an 8px pink glow, both eased in
// over 0.18s; no rays. `rise` is that transition's progress, 0 at rest.
#include <QColor>
#include <QPixmap>
#include <QPointF>
#include <QSizeF>

class QPainter;

namespace stencil::support {

  inline constexpr int VC_MARK_RISE_MS = 180;     // ground.css: transform 0.18s ease-out
  inline constexpr double VC_MARK_TILT = -6;      // deg
  inline constexpr double VC_MARK_GROW = 1.1;

  // The mark `pm` at `size` round `centre`, tipped and lit by `rise`; the glow in `pink` at 70%.
  void paintViceMark(QPainter& p, const QPixmap& pm, const QPointF& centre, const QSizeF& size, double rise, const QColor& pink);

}  // namespace stencil::support
