#pragma once
// The feelstencil skin's tokens (browser css/feelstencil/tokens.css): the tile in the accent's own hue at five
// lightnesses (oklch, chroma capped) and the ink on it; light frosted sheets in dark ink on the light face, charcoal ones
// in white ink on the dark. Pure but for feelStencilTokensNow (skinPrefs.hpp).
#include <QColor>

namespace stencil::support {

  struct FlTokens {
    QColor tile;                                         // the accent's own colour a tile rests in (toggle.js --fl-tile)
    QColor tileHi, tileBase, tileLo, tileHot, tileDim;   // tileDim alpha carried
    QColor onTile, rim;
    QColor ink, muted, dim, pivot, rule, ruleHi, faint, well, sheet, menu, scrim;   // alpha carried
    QColor paneTop, paneFoot, rowHot, rowPointed;
    QColor danger, success, warning, disabledText;
    bool dark = false;
  };

  FlTokens feelStencilTokens(const QColor& accent, bool dark);
  // A tile in focus keeps its colour, a white shine (tokens.css --fl-shine) in its top-right corner, clear of its words.
  QColor flShine(const QColor& tile);
  const FlTokens& feelStencilTokensNow(bool dark);
  const FlTokens& feelStencilTokensNow();

}  // namespace stencil::support
