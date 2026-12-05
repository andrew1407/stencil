#pragma once
// The aqua skin's sheet and palette: the app sheet with resources/qss/aqua/ laid over it, and
// the Palette the hand-painted chrome takes while the skin is on. Twin of browser/css/aqua/.
#include "theme.hpp"
#include "../skin/SkinLookStrategy.hpp"

#include <QString>
#include <optional>

namespace stencil::support {

  // buildStylesheet(dark, accent) plus the overlay, its %AQ_*% tokens filled.
  QString buildAquaStylesheet(bool dark, const QString& accentKey);

  // The overlay alone, filled: what the drift guard checks for orphan tokens.
  QString aquaOverlay(bool dark, const QString& accentKey = QString());

  stencil::gui::Palette aquaPalette(bool dark);
  // The chat's glass beads, gel and close light (browser css/aqua/windows.css, chat.css); nullopt: the theme's own.
  std::optional<QString> aquaChatSheet(SkinLookStrategy::ChatSheet which, const stencil::gui::Palette& pal);

  // A base theme token through aqua.json `aliases`, accent-tinted like the palette; invalid if not aliased.
  QColor aquaToken(const char* css, bool dark);

}  // namespace stencil::support
