#pragma once
// The feelstencil skin's sheet and palette: the app sheet with resources/qss/feelstencil/ laid over it (%FL_*% from
// inks.hpp), and the Palette the hand-painted chrome takes while the skin is on. Twin of browser/css/feelstencil/; the
// studio ground, its light and the focused tile's lift are frames.hpp's.
#include "inks.hpp"
#include "../theme/theme.hpp"

#include <QString>

namespace stencil::support {

  QString buildFeelStencilStylesheet(bool dark, const QString& accentKey);
  // The overlay alone, filled: what the drift guard checks for orphan tokens.
  QString feelStencilOverlay(bool dark, const QString& accentKey);
  FlTokens feelStencilTokensFor(bool dark, const QString& accentKey);

  stencil::gui::Palette feelStencilPalette(bool dark);
  // windows.css .chat-msg: the user's a tile, the assistant's the faint sheet with the tile's bar at its left.
  QString feelStencilChatCardSheet(bool swapped);
  bool feelStencilBubbleColors(const QString& objectName, QColor& fill, QColor& border);
  QString feelStencilChatDockSheet();
  QString feelStencilPlacementActiveSheet();
  QColor feelStencilToken(const char* css, bool dark);
  // --fl-tile, the flat tile colour skin.js lays inline, and --fl-tile-lit, that colour with its white shine at the top
  // right, as QSS.
  QString flTile(const FlTokens& t, bool lit = false);

}  // namespace stencil::support
