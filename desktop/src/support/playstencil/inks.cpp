#include "inks.hpp"

#include "config.hpp"
#include "../retrowave/tokens.hpp"
#include "../skin/skinSheet.hpp"
#include "../theme/accentDefaults.hpp"

#include <algorithm>

namespace stencil::support {

  namespace {
    void paleInks(PsTokens& t, const Oklch& o, bool dark) {
      const auto flat = [&](double l, double alpha = 1) { return fromOklchClipped({l, std::min(o.c * 0.5, 0.015), o.h}, alpha); };
      if (dark) {   // a charcoal grey, lighter at the top, the white ribbon over it
        t.hi = flat(0.47), t.mid = flat(0.37), t.lo = flat(0.29), t.deep = flat(0.22);
        t.sheet = flat(0.3, 0.92), t.sheetHi = flat(0.37, 0.92), t.menu = flat(0.27, 0.96);
        t.wave = QColor("#f2f4f7");
        return;
      }
      t.light = false;
      t.hi = flat(0.99), t.mid = flat(0.94), t.lo = flat(0.87), t.deep = flat(0.79);
      t.sheet = QColor(250, 251, 253, 235), t.sheetHi = QColor(255, 255, 255, 245), t.menu = QColor(252, 253, 255, 247);
      t.scrim = QColor(225, 229, 235, 128);
      t.wave = QColor("#5a616d"), t.cut = QColor("#f4f6f9"), t.glyphFoot = QColor("#8b929e");
      t.ink = QColor("#33373f");
      const auto grey = [](int a) { return QColor(51, 55, 63, a); };
      t.muted = grey(189), t.dim = grey(92), t.rule = grey(46), t.ruleHi = grey(102), t.well = QColor(255, 255, 255, 153);
      t.glassTop = QColor(255, 255, 255, 184), t.glassFoot = QColor(255, 255, 255, 107);
      t.glassHiTop = QColor(255, 255, 255, 230), t.glassHiFoot = QColor(255, 255, 255, 153);
      t.keyTop = QColor(255, 255, 255, 242), t.keyFoot = QColor(238, 241, 245, 217);
      t.keyHotTop = QColor("#ffffff"), t.keyHotFoot = QColor("#f2f4f7"), t.litTop = QColor("#ffffff"), t.litFoot = QColor("#e2e6ec");
      t.rowHot = grey(31), t.rowHotMid = grey(8);
      t.glow = grey(56), t.drop = QColor(255, 255, 255, 191), t.rim = QColor("#ffffff");
      t.halo = grey(89), t.faint = grey(31);
      t.danger = t.dangerGlyph = QColor("#c62828");
      t.success = QColor("#2e7d32"), t.warning = QColor("#a86b00"), t.disabledBg = grey(10);
    }
  }  // namespace

  PsTokens playStencilTokens(const QColor& ground, bool pale, bool dark) {
    const Oklch o = toOklch(ground.isValid() ? ground : QColor(stencil::gui::DEFAULT_ACCENT_HEX));
    const double l = o.l, c = o.c, h = o.h, grey = std::max(0.0, 1 - c * 10);
    // tokens.css: oklch(from --ps-src calc(base + (l - base) * pull * grey) min(c * k, cap) h / alpha).
    const auto sunk = [&](double base, double pull, double k, double cap, double alpha = 1) {
      return fromOklchClipped({base + (l - base) * pull * grey, std::min(c * k, cap), h}, alpha);
    };
    PsTokens t;
    t.pale = pale;
    t.dark = dark;
    if (dark) {
      t.hi = sunk(0.33, 0.3, 0.35, 0.06), t.mid = sunk(0.2, 0.3, 0.3, 0.05), t.lo = sunk(0.12, 0.3, 0.25, 0.04);
      t.deep = sunk(0.06, 0.3, 0.2, 0.03), t.sheet = sunk(0.18, 0.2, 0.3, 0.04, 0.9), t.sheetHi = sunk(0.26, 0.2, 0.3, 0.05, 0.9);
      t.menu = sunk(0.15, 0.2, 0.3, 0.04, 0.95), t.scrim = QColor(0, 0, 0, 128);
      t.wave = fromOklchClipped({0.9, std::min(c * 0.3, 0.05), h});
      t.glyphFoot = fromOklchClipped({0.78, std::min(c * 0.3, 0.05), h});
    } else {
      t.hi = sunk(0.74, 0.6, 0.55, 0.1), t.mid = sunk(0.57, 0.6, 0.7, 0.13), t.lo = sunk(0.4, 0.6, 0.65, 0.12);
      t.deep = sunk(0.27, 0.6, 0.55, 0.1), t.sheet = sunk(0.36, 0.3, 0.5, 0.09, 0.9), t.sheetHi = sunk(0.48, 0.3, 0.55, 0.1, 0.9);
      t.menu = sunk(0.3, 0.3, 0.5, 0.08, 0.94), t.scrim = sunk(0.22, 0.3, 0.4, 0.06, 0.45);
      t.wave = QColor(Qt::white);
      t.glyphFoot = fromOklchClipped({0.86, std::min(c * 0.4, 0.08), h});
    }
    t.cut = t.lo;
    const auto white = [](int a) { return QColor(255, 255, 255, a); };
    t.ink = white(255), t.muted = white(204), t.dim = white(107), t.rule = white(77), t.ruleHi = white(158);
    t.well = QColor(0, 0, 0, 41), t.halo = white(217), t.faint = white(36);
    t.glassTop = white(41), t.glassFoot = white(13), t.glassHiTop = white(61), t.glassHiFoot = white(23);
    t.keyTop = white(56), t.keyFoot = white(15), t.keyHotTop = white(92), t.keyHotFoot = white(31);
    t.litTop = white(148), t.litFoot = white(66), t.rowHot = white(87), t.rowHotMid = white(26);
    t.glow = white(140), t.drop = QColor(0, 0, 0, 102), t.rim = white(102);
    t.danger = QColor("#ff7a7a"), t.dangerGlyph = QColor("#ffd2d2"), t.success = QColor("#9ff0b4"), t.warning = QColor("#ffe08a");
    t.disabledBg = white(10);
    if (pale) paleInks(t, o, dark);
    return t;
  }

  const PsTokens& playStencilTokensNow(bool dark) {
    static FaceKept<PsTokens, QColor> kept;
    const QColor accent = skinAccent();
    return kept.of(dark, accent, [&accent, dark] { return playStencilTokens(accent, psIsPale(accent.name()), dark); });
  }

  const PsTokens& playStencilTokensNow() { return playStencilTokensNow(skinDark()); }

}  // namespace stencil::support
