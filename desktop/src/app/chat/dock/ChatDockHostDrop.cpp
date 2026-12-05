// Where a drop puts the chat: a dock on the band's side, or a float with its top-left on the drop, grown out of
// the cursor (browser chat/panel/api.js openAt).
#include "ChatDockHost.hpp"
#include "ChatDock.hpp"
#include "WindowActions.hpp"
#include "modalReveal.hpp"   // topLeftAt, cursorOrigin

#include <QAction>
#include <QGuiApplication>
#include <QMainWindow>
#include <QScreen>

namespace stencil::gui {

  namespace {
    // A close still sliding counts as closed: it finishes leaving at once, so the drop reopens it.
    bool settleClosing(ChatDockHost& chrome, QDockWidget* dock) {
      if (chrome.chatClosing) {
        chrome.stopChatAnim();
        dock->hide();
      }
      return dock->isVisible();
    }
  }  // namespace

  void ChatDockHost::openChatDocked(Qt::DockWidgetArea area) {
    if (!chatDock() || tearingDown()) return;
    if (settleClosing(*this, chatDock())) {
      dockChatTo(area);
      return;
    }
    setChatCompactPopover(false);
    dockChatTo(area);       // hidden, it is placed at once and the open below slides in there
    hooks.clearPopoverAnchor();   // an anchored open is the compact popover
    if (hooks.acts->chat) hooks.acts->chat->setChecked(true);
    else setChatShown(true, /*animate=*/true);
  }

  void ChatDockHost::openChatFloatingAt(const QPoint& global) {
    if (!chatDock() || tearingDown()) return;
    const QSize size = chatFloatRect.isValid() ? chatFloatRect.size() : chatDock()->floatingDefaultSize();
    const QScreen* screen = w.screen() ? w.screen() : QGuiApplication::primaryScreen();
    chatFloatRect = QRect(support::topLeftAt(global, size, screen->availableGeometry()), size);
    if (!settleClosing(*this, chatDock())) {
      setChatCompactPopover(false);
      chatDock()->setFloating(true);
      chatDock()->setGeometry(chatFloatRect);
      hooks.clearPopoverAnchor();
      chatRevealFrom = support::cursorOrigin(global);   // the open below grows out of the drop
      if (hooks.acts->chat) hooks.acts->chat->setChecked(true);
      else setChatShown(true, /*animate=*/true);
      chatRevealFrom = QRect();
      return;
    }
    if (!chatDock()->isFloating()) {
      toggleChatFloat(support::cursorOrigin(global));   // out of its edge, onto chatFloatRect
      return;
    }
    setChatCompactPopover(false);   // the popover shape becomes the float it was dropped as
    support::veilForReveal(*chatDock());
    chatDock()->setGeometry(chatFloatRect);
    chatDock()->raise();
    // Moved by its dropped icon, it re-forms out of the release point as a fresh drop-open does (browser chat/dock.js).
    support::revealWindow(*chatDock(), hooks.buttonForAction(hooks.acts->chat), support::cursorOrigin(global));
  }

}  // namespace stencil::gui
