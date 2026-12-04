#include "inks.hpp"

#include "../retrowave/tokens.hpp"
#include "../skinPrefs.hpp"
#include "../theme/accentDefaults.hpp"

#include <algorithm>

namespace stencil::support {

  namespace {
    // A colour past sRGB painted as the browser paints it: each channel clipped.
    QColor clipped(const QColor& c) {
      const auto at = [](float v) { return std::clamp(v, 0.0f, 1.0f); };
      return QColor::fromRgbF(at(c.redF()), at(c.greenF()), at(c.blueF()));
    }

    // color-mix(in oklch, a k, b), the hue the shorter way round.
    QColor mixOklch(const QColor& a, double k, const QColor& b) {
      const Oklch x = toOklch(a), y = toOklch(b);
      double dh = x.h - y.h;
      if (dh > 180) dh -= 360;
      if (dh < -180) dh += 360;
      const double h = y.c < 1e-4 ? x.h : x.c < 1e-4 ? y.h : y.h + dh * k;
      return clipped(fromOklch({x.l * k + y.l * (1 - k), x.c * k + y.c * (1 - k), h}));
    }
  }  // namespace

  ViceTokens viceTokens(const QColor& accent, bool dark) {
    const Oklch o = toOklch(accent.isValid() ? accent : QColor(stencil::gui::DEFAULT_ACCENT_HEX));
    ViceTokens t;
    t.pink = clipped(fromOklch({std::max(o.l, 0.8), std::max(0.08, std::min(o.c, 0.16)), o.h}));
    t.deep = clipped(fromOklch({std::max(0.45, std::min(o.l, 0.6)), std::max(o.c, 0.12), o.h}));
    t.black = VC_BLACK;
    t.ground = QColor(dark ? "#15131b" : "#7cbfee");   // the day face's ground is the map's sea
    t.night = QColor("#1d1b24");
    t.card = VC_CARD;
    t.veil = VC_VEIL;
    t.veilDeep = VC_VEIL_DEEP;
    t.legend = QColor(46, 60, 88, 247);
    t.blue = QColor("#1c5583");
    t.sky = QColor("#6cc9f2");
    t.sea = QColor("#7cbfee");
    t.green = QColor("#0d8a48");
    t.dead = QColor("#2c3d52");
    t.deadInk = QColor("#8d97a6");
    t.money = QColor("#5fd07a");
    t.ink = VC_INK;
    t.muted = QColor("#d4cfdc");
    t.danger = QColor("#b23a55");
    t.success = QColor("#17a85b");
    t.warning = QColor("#f2c12e");
    t.disabledText = QColor("#6b6675");
    t.fieldEdge = rwMix(t.pink, 0.55, t.black);
    t.menuHead = mixOklch(t.pink, 0.85, t.black);
    t.coordTable = rwMix(t.sea, 0.45, t.card);
    t.coordEven = rwMix(t.sea, 0.55, t.card);
    t.slate = rwMix(QColor(t.legend.red(), t.legend.green(), t.legend.blue()), 0.97, t.black);
    return t;
  }

  const ViceTokens& viceTokensNow() {
    static ViceTokens cached;
    static QRgb accent = 0;
    static int face = -1;
    const QColor now = skinAccent().isValid() ? skinAccent() : QColor(stencil::gui::DEFAULT_ACCENT_HEX);
    if (face != int(skinDark()) || accent != now.rgb()) {
      cached = viceTokens(now, skinDark());
      accent = now.rgb();
      face = int(skinDark());
    }
    return cached;
  }

}  // namespace stencil::support
