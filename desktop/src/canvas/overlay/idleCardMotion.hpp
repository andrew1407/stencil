#pragma once
// The card paints its `image` glyph by hand (canvas/CanvasWidget.cpp) rather than through
// support/iconSet - that would drag Qt6::Svg into every headless target compiling the canvas -
// so the app-wide hover watcher (support/icon/iconMotion.hpp) cannot reach it.
// These mirror the canon's entry for that glyph (common/config/iconMotion.json, "image",
// mode "settle"); tests/support/icon/iconMotion.headless.cpp pins every one against the JSON.
class QPolygonF;

namespace stencil::gui {

  // The settle hand-evaluated (idleCardMotion.cpp): the sun's rise at `ms` into the play, and the ridge
  // polyline drawn up to `frac` of its length (stroke-dashoffset 23 → 0).
  double idleGlyphOrbDy(double ms);
  QPolygonF idleGlyphRidgeUpTo(double frac);

  inline constexpr double IDLE_GLYPH_RIDGE_MS = 340;       // parts[ic-ridge].durationMs
  inline constexpr double IDLE_GLYPH_RIDGE_LEN = 23;       // …dashArray — the polyline's length
  inline constexpr double IDLE_GLYPH_ORB_MS = 300;         // parts[ic-orb].durationMs
  inline constexpr double IDLE_GLYPH_ORB_DELAY_MS = 90;     // …delayMs
  inline constexpr double IDLE_GLYPH_ORB_DROP = -1.6;      // …keyframes[0].translate y
  inline constexpr double IDLE_GLYPH_ORB_OVERSHOOT = 0.3;  // …keyframes[1] (at 70%)
  // The whole play — the later of the two parts' ends (90 + 300).
  inline constexpr double IDLE_GLYPH_PLAY_MS = 390;
  // The card's own arrival when a picture leaves (browser css/animations/overlay/hovers.css idleCard*,
  // ui/motion/control/idleArrival.js): grown from 0.86 (Transition), risen 28px (Sliding), traced in light (Neon), or gathered.
  inline constexpr int IDLE_CARD_ARRIVE_MS = 340;
  inline constexpr double IDLE_CARD_ARRIVE_FROM = 0.86;
  inline constexpr double IDLE_CARD_SLIDE_PX = 28;
  inline constexpr int IDLE_CARD_NEON_MS = 520;
  inline constexpr double IDLE_CARD_NEON_WIPE = 0.6;   // share of the Neon arrival the card's wipe takes (revealNeon.js)
  inline constexpr int IDLE_CARD_GATHER_MS = 520;     // browser IDLE_GATHER_MS
  inline constexpr int IDLE_CARD_GATHER_CELLS = 600;  // browser MARK_COLS × MARK_ROWS
  inline constexpr double IDLE_CARD_FORM_FROM = 0.62; // the card shows from here of the gather (browser markForm)

}  // namespace stencil::gui
