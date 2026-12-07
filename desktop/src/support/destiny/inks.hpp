#pragma once
// The destiny skin's tokens (browser css/destiny/tokens.css): every glow, slot and panel from the one accent in OKLCH,
// its chroma kept, a grey, white or black pick drawing the ground's lightness towards its own; and the dark and light
// faces' fixed colours. Pure but for destinyTokensNow, which reads the session's accent and face (skinPrefs.hpp).
#include "../retrowave/tokens.hpp"   // Oklch

#include <QColor>

namespace stencil::support {

  struct DestinyTokens {
    QColor glow, flare, lit, slot, deep, black;       // the accent's lights, brightest to darkest, and the slot's rim
    QColor ground, panel, well, tile, tile2;           // the night's surfaces (panel carries its alpha)
    QColor rule, ruleHi, frame, ink, muted, dim, gold, label;   // label: --ds-label, the tan of titles and read-outs
    QColor sheet, menu, note, strip, scrim;            // the windows' surfaces, alpha carried
    QColor trackRule, vignette, slotInk, barInk, danger, warning;
    QColor barHead, barMid;                            // a hovered row's bar at 0 and 55%, transparent at its end
    Oklch flareLch, glowLch, litLch, ruleLch;           // the unclipped values CSS mixes, before sRGB clips them
  };

  DestinyTokens destinyTokens(const QColor& accent, bool dark);
  // The session accent's tokens on the face `dark`, or on the one painted now; kept while that accent holds.
  const DestinyTokens& destinyTokensNow(bool dark);
  const DestinyTokens& destinyTokensNow();

  // color-mix(in oklch, a k, b) unclipped: lightness and chroma mixed straight, the hue along the shorter arc, and a
  // near-grey side's hue powerless (Chrome keeps the accent's: --ds-rule over #262a25 stays at the accent's hue).
  Oklch oklchMixLch(const Oklch& a, double k, const Oklch& b);
  QColor oklchMix(const Oklch& a, double k, const Oklch& b);
  QColor oklchMix(const QColor& a, double k, const QColor& b);

}  // namespace stencil::support
