#pragma once
// The retrowave skin's lit rows (browser css/retrowave/glow.css): over a menu's or a selector list's rows as they
// painted, each row's words and glyphs glow by its state — at rest in the neon, hovered brighter, chosen in the second
// neon — the light cut away from the row's own crisp ink and cached per row look, so a repaint blurs nothing.
#include "../glow.hpp"

class QPainter;
class QWidget;

namespace stencil::support {

  enum class RwRowState { REST, HOVER, CHOSEN };

  // glow.css's text-shadow per state; the day face's own (t.glowBase < 1).
  QVector<RwShadow> rwRowGlow(RwRowState state, const RetrowaveTokens& t);

  // Every visible row of `w` (a QMenu, or a searchComboList's viewport), lit over what it painted.
  void paintRowGlows(QPainter& p, QWidget* w, const RetrowaveTokens& t);

  // The rows' ink cached so far (bounded), for a test that it neither leaks nor misses.
  int rwRowInkCacheSize();

}  // namespace stencil::support
