// ChatDockHost's compact popover and float shapes: the popover's rect, its open path, the float's default
// rect and the opening edge a portrait window picks. Browser twin: chat/panel.js openCompact and FLOAT_DEFAULT.
#include "ChatDockHost.hpp"
#include "ChatDock.hpp"
#include "NarrowLayout.hpp"
#include "WindowActions.hpp"
#include "popover.hpp"
#include "modalReveal.hpp"
#include "mainWindowShared.hpp"   // WINDOW_DISMISS_MS
#include "chatSlideClocks.hpp"
#include "windowMotion.hpp"   // POPUP_PACE

#include <QGuiApplication>
#include <QMainWindow>
#include <QScreen>
#include <QTimer>

namespace stencil::gui {

  // Shared by the open and the already-there check, so the two can never disagree.
  QRect ChatDockHost::compactChatRect(QWidget* anchor) const {
    if (!chatDock() || !anchor) return {};
    if (narrow() && narrow()->chatModal()) return narrow()->chatModalRect();   // browser chat/touch.css: .chat-open is the modal
    const QRect anchorRect(anchor->mapToGlobal(QPoint(0, 0)), anchor->size());
    const QRect screen = anchor->screen()->availableGeometry();
    return support::popoverRect(anchorRect, chatDock()->compactDefaultSize(), screen);
  }

  // Browser chat/panel.js FLOAT_DEFAULT/clampFloatRect parity; the insets clear the whole toolbar row.
  QRect ChatDockHost::defaultChatFloatRect() const {
    if (!chatDock()) return {};
    const QSize size = chatDock()->floatingDefaultSize();
    const QRect screen = w.screen() ? w.screen()->availableGeometry()
                                        : QGuiApplication::primaryScreen()->availableGeometry();
    constexpr int INSET_X = 220;
    constexpr int INSET_Y = 160;
    const QPoint at(w.geometry().left() + INSET_X, w.geometry().top() + INSET_Y);
    QRect r(at, size);
    if (r.right() > screen.right()) r.moveRight(screen.right());
    if (r.bottom() > screen.bottom()) r.moveBottom(screen.bottom());
    if (r.left() < screen.left()) r.moveLeft(screen.left());
    if (r.top() < screen.top()) r.moveTop(screen.top());
    return r;
  }

  void ChatDockHost::openChatCompactNow(QWidget* anchor) {
    if (!chatDock() || tearingDown() || !anchor) return;
    stopChatAnim();   // with motion reduced the slide-out may still be pinned
    // Remember the docked layout this popover displaces, so a later full open restores it.
    if (!chatDock()->isFloating()) {
      const Qt::DockWidgetArea area = w.dockWidgetArea(chatDock());
      if (area != Qt::NoDockWidgetArea) chatCompactPrevArea = area;
    }
    if (narrow() && narrow()->chatModal()) narrow()->formChatModal();   // it remembers the dock it leaves
    chatDock()->setFloating(true);
    chatDock()->setGeometry(compactChatRect(anchor));
    support::veilForReveal(*chatDock());
    chatDock()->show();
    // The incoming one flies OUT of the icon; reaching here always means a real open.
    const ScopedMotionPace pace(POPUP_PACE);
    support::revealWindow(*chatDock(), hooks.buttonForAction(hooks.acts->chat));
    chatDock()->raise();
    chatDock()->activateWindow();
    chatDock()->focusInput();
    setChatCompactPopover(true);  // after setFloating: adoption hooks fired above
  }

  // browser geometry.js openingDock + dock.js fitOpening: top when the window is narrower than tall, else left.
  void ChatDockHost::fitChatOpening() {
    if (!chatDock() || chatPlaced || chatCompactPopover || chatDock()->isFloating() || chatDock()->isVisible()) return;
    if (narrow() && narrow()->chatModal()) return;
    const bool portrait = w.width() > 0 && w.height() > 0 && w.width() < w.height();
    const Qt::DockWidgetArea area = portrait ? Qt::TopDockWidgetArea : Qt::LeftDockWidgetArea;
    if (w.dockWidgetArea(chatDock()) != area) w.addDockWidget(area, chatDock(), Qt::Vertical);   // stacked, never beside the top's other dock
  }

  // One door for the flag: the dock forbids its title-bar drag while this is set, so a
  // missed clear here would leave the full-shape panel unable to move or re-dock.
  void ChatDockHost::setChatCompactPopover(bool isOn) {
    chatCompactPopover = isOn;
    if (chatDock()) chatDock()->setCompactPopover(isOn);
  }

  void ChatDockHost::openChatCompact(QWidget* anchor) {
    if (!chatDock() || tearingDown() || !anchor) return;
    stopChatAnim();  // a popover open mid-slide wins outright (setChatShown rule)
    // A chat already on screen in its FULL shape LEAVES through the animated path first, one window at a time.
    // Already pinned where this gesture wants it: raise and focus, no flight.
    if (chatCompactShowing() && chatDock()->geometry() == compactChatRect(anchor)) {
      chatDock()->raise();
      chatDock()->activateWindow();
      chatDock()->focusInput();
      return;
    }
    // Anything else LEAVES first — a compact float that has to move included; teleporting it read as "the chat vanished".
    if (chatDock()->isVisible()) {
      const int outMs = chatDock()->isFloating() ? WINDOW_DISMISS_MS : int(chatCloseMs() * SIDE_CHAT_CLOSE_PACE);
      setChatCompactPopover(false);   // it is leaving; the next open re-establishes it
      setChatShown(false, /*animate=*/true);
      QPointer<QWidget> pin(anchor);
      QTimer::singleShot(support::motionReduced() ? 0 : support::motionMs(outMs), &w, [this, pin] {
        if (pin) openChatCompactNow(pin);
      });
      return;
    }
    openChatCompactNow(anchor);
  }

  bool ChatDockHost::chatCompactShowing() const {
    return chatCompactPopover && chatDock() && chatDock()->isFloating() &&
           chatDock()->isVisible();
  }

}  // namespace stencil::gui
