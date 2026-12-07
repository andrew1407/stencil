#pragma once
// The creed skin's sheet and palette: the app sheet with resources/qss/creed/ laid over it (%CR_*% from inks.hpp),
// and the Palette the hand-painted chrome takes while the skin is on. Twin of browser/css/creed/; the moving sky and
// the panels' glass are frames.hpp's.
#include "../theme/theme.hpp"

#include <QString>

namespace stencil::support {

  QString buildCreedStylesheet(bool dark, const QString& accentKey);
  // The overlay alone, filled: what the drift guard checks for orphan tokens.
  QString creedOverlay(bool dark, const QString& accentKey);

  stencil::gui::Palette creedPalette(bool dark);
  // windows.css .chat-msg: the user's the brighter glass, the assistant's the glass with a pale rule at its left.
  QString creedChatCardSheet(bool swapped);
  bool creedBubbleColors(const QString& objectName, QColor& fill, QColor& border);
  // windows.css #chat-panel: the glass in the gold frame, its header clear over a fading pale rule, its buttons keycaps;
  // the dock it is set to wears the gold bar (tiles.css .chat-hbtn.chat-dock-btn-active).
  QString creedChatDockSheet();
  QString creedPlacementActiveSheet();
  // A base theme token as tokens.css re-points it; invalid where it is left alone.
  QColor creedToken(const char* css, bool dark);

}  // namespace stencil::support
