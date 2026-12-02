#pragma once
// What one retrowave surface wears in one state (browser css/retrowave/tiles.css, glow.css, backdrop.css,
// windows.css): its fill, its tube's colour, and its outer and inset light, each reach times --rw-glow-k. Pure.
#include "glow.hpp"
#include "tokens.hpp"

#include <QColor>
#include <QVector>

namespace stencil::support {

  // A tile is a button or a selector, a field a text box, a frame one of the app's big tubes (the toolbar, the
  // canvas, the panels, the status lines) and a window a dialog, a menu, a tip or a notice.
  enum class RwKind { NONE, TILE, FIELD, FRAME, WINDOW };

  struct RwState {
    bool hover = false, active = false, focus = false, primary = false, danger = false, disabled = false;
    double on = 1;   // how lit the tube is (browser --rw-on): 1 at rest, 0.1–1.4 while it flickers
    double radius = 8;   // a tile's corner: 16 for the Controls pill (topbar.css #toggle-controls)
  };

  struct RwFace {
    QColor fill;           // invalid: the sheet's own
    QColor border;         // the tube; invalid: the sheet's own
    QColor topBorder;      // a window's top edge in the deeper shade; invalid: the border's
    QColor ring;           // a solid 1px ring just outside (box-shadow 0 0 0 1px); invalid: none
    double radius = 8;
    QVector<RwShadow> outer, inset;
  };

  // The glow's reach multiplier: the face's base, grown (never shrunk) by a surge past 1 (tokens.css .rw-flicker).
  inline double rwGlowK(const RetrowaveTokens& t, double on) { return t.glowBase * (on > 1 ? on : 1); }

  RwFace rwFace(RwKind kind, const RwState& state, const RetrowaveTokens& t);

}  // namespace stencil::support
