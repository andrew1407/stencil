#pragma once
// The destiny skin's sheet and palette: the app sheet with resources/qss/destiny/ laid over it (%DS_*% from
// inks.hpp), and the Palette the hand-painted chrome takes while the skin is on. Twin of browser/css/destiny/;
// the ground, its smoke and the panels' corner ticks are frames.hpp's.
#include "../theme/theme.hpp"

#include <QString>

namespace stencil::support {

  // buildStylesheet(dark, accent) plus the overlay, its tokens filled; records the accent as the skin's.
  QString buildDestinyStylesheet(bool dark, const QString& accentKey);
  // The overlay alone, filled: what the drift guard checks for orphan tokens.
  QString destinyOverlay(bool dark, const QString& accentKey);

  stencil::gui::Palette destinyPalette(bool dark);
  // windows.css .chat-msg: the user's a dark tile, the assistant's the strip with the lit rule at its left.
  QString destinyChatCardSheet(bool swapped);
  bool destinyBubbleColors(const QString& objectName, QColor& fill, QColor& border);
  // windows.css #chat-panel: the header the accent's bar fading right over its fading lit rule, its buttons slots;
  // the dock it is set to burns in the pale frame (tiles.css .chat-hbtn.chat-dock-btn-active).
  QString destinyChatDockSheet();
  QString destinyPlacementActiveSheet();
  // A base theme token as tokens.css re-points it; invalid where it is left alone.
  QColor destinyToken(const char* css, bool dark);

}  // namespace stencil::support
