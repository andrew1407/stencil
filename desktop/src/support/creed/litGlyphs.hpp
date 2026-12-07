#pragma once
// Creed's hovered push button (browser css/creed/tiles.css: a glyph is currentColor, so it turns gold with its words).
// Qt draws a button's icon Active by focus, never by hover, so the button is painted over with its glyph inked.
class QPushButton;

namespace stencil::support {

  bool paintLitButton(QPushButton* b);   // false: not hovered, nothing drawn

}  // namespace stencil::support
