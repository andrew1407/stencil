#pragma once
// The retrowave skin's tokens (browser css/retrowave/tokens.css): every neon lit from the one accent in OKLCH, --rw-a
// the accent made a tube, --rw-b deeper, --rw-d paler, and the night and day faces' fixed colours. Pure but for
// retrowaveTokensNow, which reads the session's accent and face (skinPrefs.hpp).
#include <QColor>

namespace stencil::support {

  // L 0–1, C ≥ 0, h in degrees; a hueless colour reads h 0, as CSS relative colour takes `none`.
  struct Oklch { double l = 0, c = 0, h = 0; };
  Oklch toOklch(const QColor& srgb);
  // Out of sRGB's gamut the colour is ExtendedRgb, its channels past 0–1 kept for mixing (retrowaveTokens clips the
  // trio it hands out), as CSS mixes the true colour and clips only to paint.
  QColor fromOklch(const Oklch& o);
  // The colour clipped to sRGB as it paints, at `alpha`.
  QColor fromOklchClipped(const Oklch& o, double alpha = 1);

  struct RetrowaveTokens {
    QColor a, b, d, inkLine;                  // the neon trio, and the day face's dark rim
    QColor core, night, deep, panel, raise, edge, ink, muted, tile;
    QColor haze, grid;                        // translucent: alpha carried
    QColor skyTop, skyMid, skyBottom;         // --rw-sky's three stops (0, 50% or 55%, 100%)
    double skyMidAt = 0.5;
    QColor danger, success, disabledText;
    double glowBase = 1;                      // how far the light reaches: the day face halves it
  };

  RetrowaveTokens retrowaveTokens(const QColor& accent, bool dark);
  // The session accent's tokens on the face `dark`, or on the one painted now; kept while that accent holds, so a
  // paint asks for them freely.
  const RetrowaveTokens& retrowaveTokensNow(bool dark);
  const RetrowaveTokens& retrowaveTokensNow();

  // color-mix(in srgb, a k, b): `k` of `a` over `b`, unrounded until the 8-bit result.
  QColor rwMix(const QColor& a, double k, const QColor& b);
  // color-mix(in srgb, c k, transparent): `c` at alpha k.
  QColor rwAlpha(const QColor& c, double k);
  // Translucent `top` laid over `under`: one solid colour.
  QColor rwOver(const QColor& top, const QColor& under);

}  // namespace stencil::support
