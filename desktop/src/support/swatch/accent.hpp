#pragma once
// An accent swatch whose look is read as it paints, as the browser's .accent-swatch takes its skin's sheet: feelstencil
// paints none, its pointed and chosen rows tiles of their own colour (tileRows.hpp);
// under playstencil each chip sits on a soft drop and the chosen or `lit` one in a shining white rim
// (css/playstencil/windows.css); every other skin paints the plain chip.
#include "../skin/SkinLookStrategy.hpp"

#include <QColor>
#include <QIcon>
#include <QPainter>

#include <functional>

namespace stencil::support {

  // `mark` paints over the chip in its 16-unit box (a ✓).
  using SwatchMark = std::function<void(QPainter&)>;
  QIcon accentSwatchIcon(const QColor& color, SwatchMark mark = {}, bool lit = false);

  // Whether the skin shows no swatch at all, its rows tiles of their own colour instead.
  inline bool swatchesHidden() { return skinTraits().hasTileSwatch; }

}  // namespace stencil::support
