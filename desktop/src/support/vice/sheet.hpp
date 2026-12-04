#pragma once
// The vice skin's sheet and palette: the app sheet with resources/qss/vice/ laid over it (%VC_*% from tokens.hpp),
// and the Palette the hand-painted chrome takes while the skin is on. Twin of browser/css/vice/; the shapes the
// sheet cannot draw are paint.hpp's, laid by frames.hpp.
#include "theme.hpp"

#include <QString>

namespace stencil::support {

  // buildStylesheet(dark, accent) plus the overlay, its tokens filled; records the accent as the skin's.
  QString buildViceStylesheet(bool dark, const QString& accentKey);
  // The overlay alone, filled: what the drift guard checks for orphan tokens.
  QString viceOverlay(bool dark, const QString& accentKey);

  stencil::gui::Palette vicePalette(bool dark);
  // chat.css and windows.css: a message a legend tile in a 2px black rim on its drop — the user's on the sea's blue, the
  // assistant's on the slate, a failure pink in a black card — squared at the tail's corner (`swapped`: the user's left).
  QString viceChatCardSheet(bool swapped);
  // windows.css #chat-panel: the dock is a window card (frames.hpp paints it), so its parts leave it bare and its
  // header buttons are the 34px tiles; what this leaves out falls to the app sheet's vice rules.
  QString viceChatDockSheet();
  // The bubble's fill and rim for its tail; false for a card that is no message.
  bool viceBubbleColors(const QString& objectName, QColor& fill, QColor& border);
  // A base theme token as tokens.css re-points it (`--bg-keywords: var(--vc-night)`); invalid where it is left alone.
  QColor viceToken(const char* css, bool dark);

}  // namespace stencil::support
