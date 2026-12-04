#pragma once
// The vice skin's tokens (browser css/vice/tokens.css): the pink is the accent on screen made light and loud
// (--vc-pink), its deeper shade --vc-deep, and the rest the skin's own fixed night, cards, legend tiles and HUD
// colours. Pure but for viceTokensNow, which reads the session's accent and face (skinPrefs.hpp).
#include <QColor>
#include <QStringList>

namespace stencil::support {

  struct ViceTokens {
    QColor pink, deep;
    QColor black, ground, night, card, veil, veilDeep, legend, blue, sky, sea, green, dead, deadInk, money, ink, muted;
    QColor danger, success, warning, disabledText;
    QColor fieldEdge;   // color-mix(in srgb, --vc-pink 55%, --vc-black): a field's rim
    QColor menuHead;    // color-mix(in oklch, --vc-pink 85%, --vc-black): a menu's group title
    QColor coordTable, coordEven;   // color-mix(in srgb, --vc-sea 45% / 55%, --vc-card): the tables' rows
    QColor slate;       // --vc-legend's 97% on --vc-black: an opaque menu slate, a field, the assistant's bubble
  };

  // The fixed tokens a painter reads without the accent: --vc-black, --vc-card, --vc-ink, --vc-veil, --vc-veil-deep.
  inline constexpr QColor VC_BLACK{0x05, 0x05, 0x06}, VC_CARD{0x5d, 0x58, 0x67}, VC_INK{0xf4, 0xf1, 0xf7};
  inline constexpr QColor VC_VEIL{46, 42, 56, 168}, VC_VEIL_DEEP{12, 11, 16, 184};
  // tokens.css --vc-head as a CSS family list; viceHeadFamilies() is the same list for a QFont, less the generic.
  inline constexpr char VC_HEAD_FONT[] = R"("Arial Black", "Arial Bold", Impact, sans-serif)";
  inline QStringList viceHeadFamilies() {
    QStringList out = QString::fromLatin1(VC_HEAD_FONT).remove(QLatin1Char('"')).split(QStringLiteral(", "));
    out.removeLast();
    return out;
  }

  // windows.css: the console's boot screen and its pale violet type and border.
  inline constexpr char VC_C64_SCREEN[] = "#3a2fb4";
  inline constexpr char VC_C64_INK[] = "#8b80ea";
  // rgba(8, 8, 10, .88): the band under a tip, a toast and the coordinate read-out.
  inline constexpr QColor VC_TIP_BAND{8, 8, 10, 224};

  ViceTokens viceTokens(const QColor& accent, bool dark);
  // The session accent's tokens on the face painted now, kept while that accent and face hold.
  const ViceTokens& viceTokensNow();

}  // namespace stencil::support
