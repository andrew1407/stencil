#include "inks.hpp"

#include "../retrowave/tokens.hpp"
#include "../skin/skinSheet.hpp"
#include "../theme/accentDefaults.hpp"
#include "../theme/theme.hpp"

#include <algorithm>

namespace stencil::support {

  bool isCreedTurned(const QColor& accent) { return accent.isValid() && accent.rgb() == stencil::gui::accentPrimary(QStringLiteral("aqua")).rgb(); }

  CreedTokens creedTokens(const QColor& accent, bool dark, bool turned) {
    // tokens.css --cr-src: Aqua, the accent the word sets, seas as Blue turned to teal; Blue seas blue (user report).
    const bool aqua = isCreedTurned(accent);
    const Oklch o = toOklch(aqua ? stencil::gui::accentPrimary(QStringLiteral("blue")) : accent.isValid() ? accent : QColor(stencil::gui::DEFAULT_ACCENT_HEX));
    const double l = o.l, c = o.c, h = o.h + (turned || aqua ? -60 : 0), grey = std::max(0.0, 1 - c * 10);
    // tokens.css: oklch(from accent calc(base + (l - base) * pull * grey) min(c * k, cap) calc(h + turn) / alpha).
    const auto sunk = [&](double base, double pull, double k, double cap, double alpha = 1) {
      return fromOklchClipped({base + (l - base) * pull * grey, std::min(c * k, cap), h}, alpha);
    };
    CreedTokens t;
    t.sea = dark ? sunk(0.33, 0.6, 0.4, 0.06) : sunk(0.47, 0.6, 0.4, 0.07);
    t.seaHi = dark ? sunk(0.52, 0.5, 0.4, 0.08) : sunk(0.66, 0.5, 0.4, 0.08);
    t.deep = dark ? sunk(0.19, 0.6, 0.35, 0.045) : sunk(0.27, 0.6, 0.35, 0.05);
    t.abyss = dark ? sunk(0.12, 0.6, 0.3, 0.035) : sunk(0.19, 0.6, 0.3, 0.04);
    t.moteNear = sunk(0.6, 0.4, 0.6, 0.1);
    t.mote = fromOklchClipped({0.93, std::min(c * 0.35, 0.09), h});
    t.moteFar = fromOklchClipped({0.98, std::min(c * 0.15, 0.04), h});
    t.glass = dark ? sunk(0.15, 0.25, 0.3, 0.035, 0.62) : sunk(0.22, 0.25, 0.3, 0.04, 0.55);
    t.glassHi = sunk(0.32, 0.25, 0.3, 0.05, 0.6);
    t.sheet = dark ? sunk(0.14, 0.2, 0.3, 0.035, 0.86) : sunk(0.2, 0.2, 0.3, 0.04, 0.82);
    t.menu = dark ? sunk(0.14, 0.2, 0.3, 0.035, 0.96) : sunk(0.2, 0.2, 0.3, 0.04, 0.94);
    t.scrim = sunk(0.16, 0.2, 0.3, 0.04, 0.55);
    t.well = QColor(4, 16, 18, 115);
    t.rule = QColor(220, 240, 236, 66);
    t.ruleHi = QColor(236, 248, 245, 158);
    t.frame = QColor(222, 204, 118, 199);
    t.muted = QColor(228, 240, 238, 189);
    t.dim = QColor(204, 218, 216, 107);
    t.disabledBg = QColor(10, 24, 26, 89);
    t.gold = QColor("#e3d07a");
    t.goldHi = QColor("#f6eebd");
    t.goldDeep = QColor("#6d6531");
    t.goldInk = QColor("#fbf4cf");
    t.rim = QColor("#bfa95a");
    t.rimHot = QColor("#efdc8c");
    t.ink = QColor("#f1f7f6");
    t.danger = QColor("#e0604f");
    return t;
  }

  const CreedTokens& creedTokensNow(bool dark) {
    static FaceKept<CreedTokens, QColor> kept;
    const QColor accent = skinAccent();
    return kept.of(dark, accent, [&accent, dark] { return creedTokens(accent, dark, isCreedTurned(accent)); });
  }

  const CreedTokens& creedTokensNow() { return creedTokensNow(skinDark()); }

}  // namespace stencil::support
