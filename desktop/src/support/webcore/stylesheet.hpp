#pragma once
// The webcore skin's sheet and palette: the app sheet with resources/qss/webcore/ laid over it,
// and the Palette the hand-painted chrome takes while the skin is on. Twin of
// browser/css/webcore/.
#include "theme.hpp"
#include "../skin/SkinLookStrategy.hpp"

#include <QString>
#include <optional>

namespace stencil::support {

  // buildStylesheet(dark, accent) plus the overlay, its %WC_*% tokens filled.
  QString buildWebcoreStylesheet(bool dark, const QString& accentKey);

  // The overlay alone, filled: what the drift guard checks for orphan tokens.
  QString webcoreOverlay(bool dark, const QString& accentKey = QString());

  stencil::gui::Palette webcorePalette(bool dark);
  // The chat's square wells; its buttons the overlay's own (browser css/webcore/chat.css). nullopt: the theme's own.
  std::optional<QString> webcoreChatSheet(SkinLookStrategy::ChatSheet which, const stencil::gui::Palette& pal);

  // One of webcore.json's own tokens (`--wc-tip-bg` …) on that face.
  QColor webcoreToken(const char* wcName, bool dark);

}  // namespace stencil::support
