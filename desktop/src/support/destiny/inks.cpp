#include "inks.hpp"

#include "../retrowave/tokens.hpp"
#include "../skin/skinSheet.hpp"
#include "../theme/accentDefaults.hpp"

#include <algorithm>
#include <cmath>

namespace stencil::support {

  namespace {
    constexpr double POWERLESS_C = 0.02;   // the tokens' greys run to 0.011; Chrome mixes none of their hues in
    double cssClamp(double lo, double v, double hi) { return std::max(lo, std::min(v, hi)); }
  }  // namespace

  Oklch oklchMixLch(const Oklch& x, double k, const Oklch& y) {
    double hx = x.h, hy = y.h;
    if (x.c < POWERLESS_C) hx = hy;
    if (y.c < POWERLESS_C) hy = hx;
    double d = hy - hx;
    if (d > 180) d -= 360;
    if (d < -180) d += 360;
    return {x.l * k + y.l * (1 - k), x.c * k + y.c * (1 - k), hx + d * (1 - k)};
  }
  QColor oklchMix(const Oklch& a, double k, const Oklch& b) { return fromOklchClipped(oklchMixLch(a, k, b)); }
  QColor oklchMix(const QColor& a, double k, const QColor& b) { return oklchMix(toOklch(a), k, toOklch(b)); }

  DestinyTokens destinyTokens(const QColor& accent, bool dark) {
    const Oklch o = toOklch(accent.isValid() ? accent : QColor(stencil::gui::DEFAULT_ACCENT_HEX));
    const double l = o.l, c = o.c, h = o.h, grey = std::max(0.0, 1 - c * 10);
    // tokens.css: oklch(from accent calc(base + (l - base) * pull * grey) min(c * k, cap) h / alpha).
    const auto sunk = [&](double base, double pull, double k, double cap, double alpha = 1) {
      return fromOklchClipped({base + (l - base) * pull * grey, std::min(c * k, cap), h}, alpha);
    };
    DestinyTokens t;
    t.flareLch = {std::max(l, 0.78), c, h};
    t.glowLch = dark ? t.flareLch : Oklch{cssClamp(0.42, l, 0.5), c, h};
    t.litLch = {cssClamp(0.5, l, 0.6), c, h};
    t.flare = fromOklchClipped(t.flareLch);
    t.glow = fromOklchClipped(t.glowLch);
    t.lit = fromOklchClipped(t.litLch);
    const auto mixed = [](const Oklch& a, double k, const char* grey) { return oklchMixLch(a, k, toOklch(QColor(grey))); };
    t.slot = fromOklchClipped({cssClamp(0.36, l, 0.42), c, h});
    t.deep = fromOklchClipped({0.2 + (l - 0.2) * 0.3 * grey, c, h});
    t.black = QColor("#040604");
    t.gold = QColor("#e2c164");
    t.slotInk = QColor("#f3efe8");
    if (dark) {
      t.ground = sunk(0.13, 0.5, 0.3, 0.03);
      t.panel = sunk(0.16, 0.3, 0.3, 0.035, 0.95);
      t.well = sunk(0.11, 0.5, 0.3, 0.03);
      t.tile = sunk(0.22, 0.3, 0.3, 0.04);
      t.tile2 = sunk(0.16, 0.3, 0.3, 0.03);
      t.ruleLch = mixed(t.litLch, 0.55, "#262a25");
      t.rule = fromOklchClipped(t.ruleLch);
      t.ruleHi = fromOklchClipped(mixed(t.glowLch, 0.6, "#9a9e96"));
      t.frame = QColor("#c9ccc4");
      t.ink = QColor("#ebe9e1");
      t.muted = QColor("#c9c8c0");   // tokens.css --ds-muted: neutral, not the glow's pink
      t.label = QColor("#a58c6e");
      t.dim = QColor("#6c6e68");
      t.barInk = QColor("#ffffff");
      t.sheet = sunk(0.13, 0.2, 0.3, 0.02, 0.93);
      t.menu = sunk(0.14, 0.2, 0.3, 0.02, 0.98);
      t.note = sunk(0.18, 0.2, 0.3, 0.02, 0.97);
      t.strip = sunk(0.1, 0.3, 0.3, 0.02, 0.75);
      t.scrim = QColor(2, 3, 2, 184);
      t.trackRule = QColor("#262926");
      t.vignette = QColor(0, 0, 0, 184);
      t.danger = QColor("#b8322c");
      t.warning = t.gold;
      t.barHead = rwAlpha(t.slot, 0.92);
      t.barMid = rwAlpha(t.slot, 0.55);
      return t;
    }
    t.ground = sunk(0.93, 0.5, 0.05, 0.006);
    t.panel = sunk(0.985, 0.3, 0.05, 0.005, 0.9);
    t.well = sunk(0.995, 0.5, 0.1, 0.005);
    t.tile = sunk(0.92, 0.3, 0.3, 0.03);
    t.tile2 = sunk(0.89, 0.3, 0.3, 0.025);
    t.ruleLch = mixed(t.litLch, 0.4, "#d3cbcb");
    t.rule = fromOklchClipped(t.ruleLch);
    t.ruleHi = fromOklchClipped(mixed(t.litLch, 0.7, "#5e5354"));
    t.frame = QColor("#3b2d2f");
    t.ink = QColor("#2a1f20");
    t.muted = QColor("#5c5455");
    t.label = QColor("#6b5640");
    t.dim = QColor("#9a9192");
    t.barInk = t.ink;
    t.sheet = sunk(0.985, 0.2, 0.3, 0.01, 0.9);
    t.menu = sunk(0.99, 0.2, 0.1, 0.008, 0.98);
    t.note = sunk(0.97, 0.2, 0.3, 0.015, 0.98);
    t.strip = sunk(0.97, 0.3, 0.3, 0.015, 0.85);
    // color-mix(in srgb, deep 30%, rgba(255,255,255,.45)): premultiplied, as CSS mixes a translucent colour.
    const double a = 0.3 + 0.7 * 0.45;
    const auto ch = [a](double d, double w) { return int(std::lround((0.3 * d + 0.7 * 0.45 * w) / a * 255)); };
    t.scrim = QColor(ch(t.deep.redF(), 1), ch(t.deep.greenF(), 1), ch(t.deep.blueF(), 1), int(std::lround(a * 255)));
    t.trackRule = QColor("#c9c1c1");
    t.vignette = QColor(40, 36, 36, 56);
    t.danger = QColor("#b3261e");
    t.warning = QColor("#9a6b00");
    t.barHead = rwAlpha(t.lit, 0.32);
    t.barMid = rwAlpha(t.lit, 0.14);
    return t;
  }

  const DestinyTokens& destinyTokensNow(bool dark) {
    static FaceKept<DestinyTokens, QColor> kept;
    const QColor accent = skinAccent();
    return kept.of(dark, accent, [&accent, dark] { return destinyTokens(accent, dark); });
  }

  const DestinyTokens& destinyTokensNow() { return destinyTokensNow(skinDark()); }

}  // namespace stencil::support
