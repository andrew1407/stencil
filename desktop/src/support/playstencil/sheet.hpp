#pragma once
// The playstencil skin's sheet and palette: the app sheet with resources/qss/playstencil/ laid over it (%PS_*% from
// inks.hpp), and the Palette the hand-painted chrome takes while the skin is on. Twin of browser/css/playstencil/; the
// moving wave and the panels' glass are frames.hpp's.
#include "inks.hpp"
#include "../theme/theme.hpp"

#include <QString>

namespace stencil::support {

  QString buildPlayStencilStylesheet(bool dark, const QString& accentKey);
  // The overlay alone, filled: what the drift guard checks for orphan tokens.
  QString playStencilOverlay(bool dark, const QString& accentKey);
  // The tokens a sheet for `accentKey` on `dark` is built from.
  PsTokens playStencilTokensFor(bool dark, const QString& accentKey);

  stencil::gui::Palette playStencilPalette(bool dark);
  // windows.css .chat-msg: the user's the brighter glass, the assistant's the glass with a white rule at its left.
  QString playStencilChatCardSheet(bool swapped);
  bool playStencilBubbleColors(const QString& objectName, QColor& fill, QColor& border);
  // windows.css #chat-panel: the pane in the white rule, its header clear over a fading rule, its buttons round glass keys.
  QString playStencilChatDockSheet();
  QString playStencilPlacementActiveSheet();
  // A base theme token as tokens.css re-points it; invalid where it is left alone.
  QColor playStencilToken(const char* css, bool dark);
  // A sheet's vertical stops (--ps-glass and its kin), top to foot.
  QString psDown(const QColor& top, const QColor& foot, double footAt = 1);

}  // namespace stencil::support
