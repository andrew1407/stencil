#pragma once
// The playstencil skin's tokens (browser css/playstencil/tokens.css): the ground in the accent's own hue, a wash from
// bright at the top to deep at the foot, its chroma capped; white ink and faint white glass over it; the dark face the
// same ground near black; a pale pick (config.hpp psIsPale) silver-white in grey ink, its dark face charcoal. Pure but
// for playStencilTokensNow (skinPrefs.hpp).
#include <QColor>

namespace stencil::support {

  struct PsTokens {
    QColor hi, mid, lo, deep;                          // the ground's wash, head to foot
    QColor sheet, sheetHi, menu, scrim;                // alpha carried
    QColor wave, cut, glyphFoot;                       // the ribbon, a solid glyph's cut lines, a glyph's lit foot
    QColor ink, muted, dim, rule, ruleHi, well, halo, faint;   // alpha carried
    QColor glassTop, glassFoot, glassHiTop, glassHiFoot, keyTop, keyFoot, keyHotTop, keyHotFoot, litTop, litFoot;
    QColor rowHot, rowHotMid;                          // the focus wash at its head and at 70%, gone by its end
    QColor glow, drop, rim;                            // box-shadow inks: --ps-glow, --ps-drop, --ps-rim
    QColor danger, dangerGlyph, success, warning, disabledBg;
    bool pale = false, dark = false, light = true;     // `light`: the wave adds as light, else lies as grey ink
  };

  // `ground` the accent's colour the page is laid on.
  PsTokens playStencilTokens(const QColor& ground, bool pale, bool dark);
  // The session accent's tokens on the face `dark`, or on the one painted now; kept while that accent holds.
  const PsTokens& playStencilTokensNow(bool dark);
  const PsTokens& playStencilTokensNow();

}  // namespace stencil::support
