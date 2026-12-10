#pragma once
// The chat body's bottom corners that sit in its window's own (browser panel.css): marked on the body and the
// composer so the dock sheet (chatSheets.cpp) rounds them with the window's corner.

class QWidget;

namespace stencil::gui::chatdock {

  // Marks which of the body's bottom corners sit in its window's ("l", "r", "lr" or ""; "float" for all four of a
  // floating chat's), on the body, the composer and the title bar, kept current as the dock moves. Installs once.
  void fitWindowCorners(QWidget* body);

}  // namespace stencil::gui::chatdock
