#pragma once
// The retrowave skin's icons (common/config/retrowave.json `icons`): every line-art glyph of icons.json redrawn as a
// neon tube — a faint halo, the tube and a hot white core — all in the glyph's own colour, so a control's neon lights
// its glyph too. By day the halo is a dark rim in `inkLine`. Twin of browser/js/ui/retrowave/icons.js.
#include <QColor>
#include <QString>

namespace stencil::support {

  // Inner markup on the 24 grid in currentColor (the icon set bakes the colour asked for); empty for an unknown name.
  QString retrowaveIconMarkup(const QString& name, bool dark, const QColor& inkLine);

}  // namespace stencil::support
