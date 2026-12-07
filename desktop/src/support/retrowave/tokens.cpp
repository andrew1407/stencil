#include "tokens.hpp"

#include "../skin/skinSheet.hpp"
#include "../theme/accentDefaults.hpp"

#include <algorithm>
#include <cmath>

namespace stencil::support {

  namespace {
    constexpr double PI = 3.14159265358979323846;
    // A chroma under this reads hueless: CSS gives such a colour a `none` hue, 0 in a calc.
    constexpr double HUELESS_C = 1e-4;

    double toLinear(double c) { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); }
    double toGamma(double c) { return c <= 0.0031308 ? 12.92 * c : 1.055 * std::pow(c, 1 / 2.4) - 0.055; }
    // CSS clamp(lo, v, hi): lo wins when it passes hi.
    double cssClamp(double lo, double v, double hi) { return std::max(lo, std::min(v, hi)); }
    // 1 for a grey, 0 for any real colour: a hueless accent takes ice blue and lilac as companions.
    double greyness(double c) { return 1 - std::min(c / 0.04, 1.0); }
  }  // namespace

  Oklch toOklch(const QColor& srgb) {
    const double r = toLinear(srgb.redF()), g = toLinear(srgb.greenF()), b = toLinear(srgb.blueF());
    const double l = std::cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
    const double m = std::cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
    const double s = std::cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
    const double L = 0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s;
    const double A = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s;
    const double B = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s;
    const double C = std::hypot(A, B);
    double h = C < HUELESS_C ? 0 : std::atan2(B, A) * 180 / PI;
    if (h < 0) h += 360;
    return {L, C, h};
  }

  QColor fromOklch(const Oklch& o) {
    const double hr = o.h * PI / 180, A = o.c * std::cos(hr), B = o.c * std::sin(hr);
    const double l = std::pow(o.l + 0.3963377774 * A + 0.2158037573 * B, 3);
    const double m = std::pow(o.l - 0.1055613458 * A - 0.0638541728 * B, 3);
    const double s = std::pow(o.l - 0.0894841775 * A - 1.2914855480 * B, 3);
    // Unclipped, as CSS keeps an out-of-gamut colour until it paints: a color-mix of it (the tile) mixes the true value.
    const auto channel = [](double lin) { return lin < 0 ? -toGamma(-lin) : toGamma(lin); };
    return QColor::fromRgbF(float(channel(4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s)),
                            float(channel(-1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s)),
                            float(channel(-0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s)));
  }

  QColor fromOklchClipped(const Oklch& o, double alpha) {
    QColor c = fromOklch(o).toRgb();
    c.setAlphaF(float(alpha));
    return c;
  }

  QColor rwMix(const QColor& a, double k, const QColor& b) {
    const auto mix = [k](float x, float y) { return float(std::clamp(x * k + y * (1 - k), 0.0, 1.0)); };
    return QColor::fromRgbF(mix(a.redF(), b.redF()), mix(a.greenF(), b.greenF()), mix(a.blueF(), b.blueF()));
  }

  QColor rwAlpha(const QColor& c, double k) {
    QColor out = c;
    out.setAlphaF(float(std::clamp(k, 0.0, 1.0)));
    return out;
  }

  QColor rwOver(const QColor& top, const QColor& under) { return rwMix(rwAlpha(top, 1), top.alphaF(), under); }

  RetrowaveTokens retrowaveTokens(const QColor& accent, bool dark) {
    const Oklch o = toOklch(accent.isValid() ? accent : QColor(stencil::gui::DEFAULT_ACCENT_HEX));
    const double l = o.l, c = o.c, h = o.h, grey = greyness(c);
    const double lift = std::clamp((l - 0.1) * 3, 0.0, 1.0);   // a near-black accent gains no chroma
    RetrowaveTokens t;
    if (dark) {
      t.a = fromOklch({cssClamp(0.86 - std::min(c, 0.18), l, 0.96 - std::min(c, 0.2)),
                       std::max(c * 1.3, std::min(c * 3, 0.22) * lift), h});
      t.b = fromOklch({cssClamp(0.6, l, 0.7), std::max({c * 1.35, std::min(c * 3, 0.24) * lift, 0.15 * grey}), h + 265 * grey});
      t.d = fromOklch({std::max(l, 0.85), std::max(c, 0.09 * grey), h + 215 * grey});
    } else {
      t.a = fromOklch({cssClamp(0.3, l, 0.5 + std::min(c, 0.08)), std::max(c * 1.3, std::min(c * 3, 0.22)), h});
      t.b = fromOklch({cssClamp(0.36, l, 0.5), std::max({c * 1.3, std::min(c * 3, 0.24), 0.14 * grey}), h + 265 * grey});
      t.d = fromOklch({cssClamp(0.46, l, 0.66), std::max(c, 0.1 * grey), h + 215 * grey});
    }
    t.inkLine = fromOklch({0.26, 0.1, h});
    t.core = QColor("#ffffff");
    t.danger = QColor("#ff3b6b");
    t.night = QColor(dark ? "#0a0220" : "#f3eefd");
    t.deep = QColor(dark ? "#120632" : "#ffffff");
    t.panel = QColor(dark ? "#160838" : "#faf7ff");
    t.raise = QColor(dark ? "#22104f" : "#ece4fb");
    t.edge = rwMix(t.a, 0.35, QColor(dark ? "#2a1660" : "#d9cdf0"));
    t.ink = QColor(dark ? "#f4ecff" : "#24123f");
    t.muted = QColor(dark ? "#a996cf" : "#6d5c8c");
    t.tile = dark ? rwMix(QColor("#0b0326"), 0.88, t.a) : rwMix(QColor("#ffffff"), 0.92, t.a);
    t.glowBase = dark ? 1 : 0.55;
    t.success = QColor(dark ? "#3dffb0" : "#12a86e");
    t.disabledText = QColor(dark ? "#6f5a94" : "#a597c2");
    if (dark) {
      t.skyTop = QColor("#07011a");
      t.skyMid = rwMix(QColor("#12042e"), 0.85, t.a);
      t.skyBottom = rwMix(QColor("#1c0838"), 0.7, t.a);
    } else {
      t.skyTop = QColor("#fbf8ff");
      t.skyMid = QColor("#f4eefe");
      t.skyMidAt = 0.55;
      t.skyBottom = rwMix(QColor("#ffffff"), 0.84, t.a);
    }
    // Mixed from the true colours above; painted clipped to sRGB (a channel past 0–1 with alpha paints a wrong hue).
    t.a = t.a.toRgb(); t.b = t.b.toRgb(); t.d = t.d.toRgb(); t.inkLine = t.inkLine.toRgb();
    t.haze = rwAlpha(t.a, dark ? 0.6 : 0.3);
    t.grid = rwAlpha(t.a, dark ? 0.14 : 0.12);
    return t;
  }

  const RetrowaveTokens& retrowaveTokensNow(bool dark) {
    static FaceKept<RetrowaveTokens, QColor> kept;
    const QColor accent = skinAccent();
    return kept.of(dark, accent, [&accent, dark] { return retrowaveTokens(accent, dark); });
  }

  const RetrowaveTokens& retrowaveTokensNow() { return retrowaveTokensNow(skinDark()); }

}  // namespace stencil::support
