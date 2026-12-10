#include "inks.hpp"

#include "config.hpp"
#include "../retrowave/tokens.hpp"
#include "../skin/skinSheet.hpp"

#include <algorithm>

namespace stencil::support {

  QColor flShine(const QColor& tile) {
    const double a = 0.34;   // rgba(255, 255, 255, .34) over the tile
    return QColor::fromRgbF(tile.redF() + (1 - tile.redF()) * a, tile.greenF() + (1 - tile.greenF()) * a, tile.blueF() + (1 - tile.blueF()) * a);
  }

  FlTokens feelStencilTokens(const QColor& accent, bool dark) {
    const QString hex = flTileHex(accent.isValid() ? accent.name() : QString());
    const QColor src(hex.isEmpty() ? QString::fromLatin1(FL_DEFAULT_TILE) : hex);
    const Oklch o = toOklch(src);
    // tokens.css: oklch(from --fl-src l min(c * k, cap) h / alpha).
    const auto at = [&](double l, double k, double cap, double alpha = 1) { return fromOklchClipped({l, std::min(o.c * k, cap), o.h}, alpha); };
    FlTokens t;
    t.dark = dark;
    t.tile = src;
    t.onTile = flTileInk(src.name());
    if (dark) {
      t.tileHi = at(0.64, 1.05, 0.19), t.tileBase = at(0.5, 1, 0.17), t.tileLo = at(0.4, 0.95, 0.15);
      t.tileHot = at(0.74, 1.1, 0.2), t.tileDim = at(0.42, 0.5, 0.07, 0.55);
      t.rim = QColor(235, 235, 235, 230);
      const auto white = [](int a) { return QColor(240, 240, 240, a); };
      t.ink = QColor("#f0f0f0"), t.muted = white(179), t.dim = white(92), t.pivot = QColor("#bdbdbd");
      t.rule = QColor(255, 255, 255, 31), t.ruleHi = QColor(255, 255, 255, 66), t.faint = QColor(255, 255, 255, 13);
      t.well = QColor(0, 0, 0, 97), t.sheet = QColor(20, 20, 20, 128), t.menu = QColor(28, 28, 28, 250);
      t.paneTop = QColor("#262626"), t.paneFoot = QColor("#191919");
      t.rowHot = t.tileBase, t.rowHot.setAlphaF(0.3);
      t.rowPointed = QColor(255, 255, 255, 26), t.scrim = QColor(0, 0, 0, 140);
      t.danger = QColor("#ff7a7a"), t.success = QColor("#8ee08a"), t.warning = QColor("#ffd36b");
      t.disabledText = QColor(255, 255, 255, 115);
      return t;
    }
    t.tileHi = at(0.7, 1.1, 0.2), t.tileBase = at(0.56, 1.05, 0.19), t.tileLo = at(0.46, 1, 0.17);
    t.tileHot = at(0.78, 1.15, 0.21), t.tileDim = at(0.7, 0.55, 0.09, 0.55);
    t.rim = QColor(255, 255, 255, 235);
    const auto black = [](int a) { return QColor(29, 29, 29, a); };
    t.ink = QColor("#1d1d1d"), t.muted = black(168), t.dim = black(92), t.pivot = QColor("#4a4a4a");
    t.rule = QColor(0, 0, 0, 31), t.ruleHi = QColor(0, 0, 0, 66), t.faint = QColor(0, 0, 0, 15);
    t.well = QColor(255, 255, 255, 235), t.sheet = QColor(246, 246, 246, 219), t.menu = QColor(248, 248, 248, 250);
    t.paneTop = QColor("#f6f6f6"), t.paneFoot = QColor("#e3e3e3");
    t.rowHot = t.tileBase, t.rowHot.setAlphaF(0.16);
    t.rowPointed = t.rowHot, t.scrim = QColor(40, 40, 40, 107);
    t.danger = QColor("#c62828"), t.success = QColor("#2e7d32"), t.warning = QColor("#a86b00");
    t.disabledText = QColor(255, 255, 255, 158);
    return t;
  }

  const FlTokens& feelStencilTokensNow(bool dark) {
    static FaceKept<FlTokens, QColor> kept;
    const QColor accent = skinAccent();
    return kept.of(dark, accent, [&accent, dark] { return feelStencilTokens(accent, dark); });
  }

  const FlTokens& feelStencilTokensNow() { return feelStencilTokensNow(skinDark()); }

}  // namespace stencil::support
