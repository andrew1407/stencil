#pragma once
// The playstencil skin's text-shadows (browser css/playstencil/tokens.css --ps-drop, --ps-shine; tiles.css, ground.css,
// windows.css): a key's words on the drop, lit (under the pointer, chosen or primary) on the shine; the section titles,
// the toolbar's captions, the ground's lines and the project's name on the drop, a window's title on the shine.
#include "../cssShadow/textRun.hpp"

namespace stencil::support {

  // The copies under `w`'s words on the face shown now, in paint order; none where the css lays none.
  QVector<TextShadow> playStencilWordShadow(const QWidget* w);
  // --ps-shine on the face shown now: a lit key's, a hovered menu row's, the chosen or hovered open-image tab's words.
  QVector<TextShadow> playStencilShine();

}  // namespace stencil::support
