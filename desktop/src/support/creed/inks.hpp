#pragma once
// The creed skin's tokens (browser css/creed/tokens.css): the sea in the accent's own hue (the Blue preset alone turned
// 60 degrees to land on teal), its chroma capped, a grey, white or black pick moving the ground's lightness towards its
// own; the glass panels over it, the gold and the pale rules fixed. Pure but for creedTokensNow (skinPrefs.hpp).
#include <QColor>

namespace stencil::support {

  struct CreedTokens {
    QColor sea, seaHi, deep, abyss;                    // the ground's gradient, surface to depth
    QColor moteNear, mote, moteFar;                    // the sea of light's colours near to far
    QColor glass, glassHi, sheet, menu, scrim;         // alpha carried
    QColor well, rule, ruleHi, frame, muted, dim;      // alpha carried
    QColor gold, goldHi, goldDeep, goldInk, rim, rimHot, ink, danger, disabledBg;
  };

  // `turned`: the accent is the Blue preset (tokens.css --cr-turn: -60).
  CreedTokens creedTokens(const QColor& accent, bool dark, bool turned);
  // The session accent's tokens on the face `dark`, or on the one painted now; kept while that accent holds.
  const CreedTokens& creedTokensNow(bool dark);
  const CreedTokens& creedTokensNow();
  // Whether `accent` is the Aqua preset's primary: its sea is Blue turned to teal.
  bool isCreedTurned(const QColor& accent);

}  // namespace stencil::support
