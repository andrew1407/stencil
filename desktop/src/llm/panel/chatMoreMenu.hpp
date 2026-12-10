#pragma once
// The "…" overflow both chat composers carry (browser js/ui/chat/composer/chatComposer.js). ONE builder, so
// the dock's menu and the context-menu flyout's cannot drift apart in rows, order or glyph.
#include <QColor>
#include <QIcon>

#include "theme.hpp"

class QAction;
class QMenu;
class QWidget;

namespace stencil::gui {

  // The rows in the browser's order; `clear` is null on a host that does not offer it.
  struct ChatMoreActions {
    QAction* attach = nullptr;
    QAction* clear = nullptr;
    QAction* swapSides = nullptr;
    QAction* settings = nullptr;
  };

  // Appends the rows to `menu` (Clear history only when `withClear`). The caller connects them
  // and owns their visibility; nothing here knows what a host does with a row.
  ChatMoreActions buildChatMoreMenu(QMenu& menu, bool withClear);

  // What every chat clear asks first, a click on Clear history or a plan's clearChat (uiStrings.json chat.clear*):
  // true once confirmed.
  bool confirmClearChat(QWidget* parent);

  // The browser's row pads, the same under every skin's menu rules; re-run when a skin swaps.
  void padChatMoreMenu(QMenu& menu);

  // The 14px glyph each row carries, re-inked on a theme flip.
  void restyleChatMoreMenu(const ChatMoreActions& actions, const QColor& ink);

  // Both composers' send (stop while `busy`): the accent's on-glyph, or a neon skin's neon (tiles.css), whose
  // dead send fades to the disabled ink instead of the style's grey.
  QIcon chatSendIcon(bool busy, const Palette& pal, int px);

}  // namespace stencil::gui
