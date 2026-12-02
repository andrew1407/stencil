#pragma once
// The retrowave skin's sheet and palette: the app sheet with resources/qss/retrowave/ laid over it (%RW_*% from
// tokens.hpp), and the Palette the hand-painted chrome takes while the skin is on. Twin of browser/css/retrowave/;
// the light the sheet cannot draw is frames.hpp's.
#include "theme.hpp"

#include <QString>

namespace stencil::support {

  // buildStylesheet(dark, accent) plus the overlay, its tokens filled; records the accent as the skin's.
  QString buildRetrowaveStylesheet(bool dark, const QString& accentKey);
  // The overlay alone, filled: what the drift guard checks for orphan tokens.
  QString retrowaveOverlay(bool dark, const QString& accentKey);

  stencil::gui::Palette retrowavePalette(bool dark);
  // A base theme token as tokens.css re-points it (`--bg-keywords: var(--rw-deep)`); invalid where it is left alone.
  QColor retrowaveToken(const char* css, bool dark);

}  // namespace stencil::support
