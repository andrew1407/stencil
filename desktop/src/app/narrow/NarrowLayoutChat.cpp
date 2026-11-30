// The open chat ≤680 (browser components/chat/touch.css): a centred modal of min(420, 100vw − 24) ×
// min(560, 100vh − 24) over a backdrop (resize.css #chat-backdrop) that closes it on a press, its
// placement buttons gone, Escape closing it. Widened again, it goes back to the dock or float it had.
#include "NarrowLayout.hpp"
#include "ChatDock.hpp"
#include "../../support/skinPrefs.hpp"

#include <QMainWindow>
#include <QPainter>
#include <QShortcut>

namespace stencil::gui {

  namespace {
    constexpr int MODAL_W = 420;
    constexpr int MODAL_H = 560;
    constexpr int MODAL_GUTTER = 24;

    // #chat-backdrop's scrim: rgba(0,0,0,0.5), aqua's and webcore's own (css/aqua|webcore/windows.css).
    class ChatScrim : public QWidget {
     public:
      using QWidget::QWidget;
     protected:
      void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.fillRect(rect(), support::isAqua() ? QColor(0, 20, 60, 46)
                           : support::isWebcore() ? QColor(0, 0, 0, 64) : QColor(0, 0, 0, 128));
      }
    };
  }  // namespace

  QRect NarrowLayout::chatModalRect() const {
    if (!ui.window) return {};
    const QRect win = ui.window->geometry();
    const QSize size(std::min(MODAL_W, win.width() - MODAL_GUTTER), std::min(MODAL_H, win.height() - MODAL_GUTTER));
    QRect r(QPoint(0, 0), size);
    r.moveCenter(win.center());
    return r;
  }

  void NarrowLayout::formChatModal() {
    ChatDock* c = ui.chat;
    if (!c || !chatModal()) return;
    if (!chatFormed) {
      chatWasFloating = c->isFloating();
      if (chatWasFloating) chatFloatRect = c->geometry();
      else if (ui.window->dockWidgetArea(c) != Qt::NoDockWidgetArea) chatArea = ui.window->dockWidgetArea(c);
      chatFormed = true;
    }
    if (!c->isFloating()) c->setFloating(true);
    c->setGeometry(chatModalRect());
    c->setModalShape(true);
    syncScrim();
  }

  void NarrowLayout::releaseChatModal() {
    if (!chatFormed || !ui.chat) return;
    chatFormed = false;
    ui.chat->setModalShape(false);
    if (hooks.dropChatPopover) hooks.dropChatPopover();
    if (chatWasFloating) ui.chat->setGeometry(chatFloatRect);
    else if (hooks.redockChat) hooks.redockChat(chatArea);
    syncScrim();
  }

  void NarrowLayout::syncScrim() {
    const bool on = chatFormed && ui.chat && ui.chat->isVisible();
    if (on && !escape) {   // the modal takes Escape as a dialog does (chat/panel/openState.js phoneModal)
      escape = new QShortcut(QKeySequence(Qt::Key_Escape), ui.chat);
      escape->setContext(Qt::WidgetWithChildrenShortcut);
      QObject::connect(escape, &QShortcut::activated, this, [this] { if (hooks.closeChat) hooks.closeChat(); });
    }
    if (escape) escape->setEnabled(on);
    if (!on) {
      if (scrim) scrim->hide();
      return;
    }
    if (!scrim) {
      scrim = new ChatScrim(ui.window);
      scrim->setObjectName(QStringLiteral("chatBackdrop"));
      scrim->installEventFilter(this);
    }
    scrim->setGeometry(ui.window->rect());
    scrim->show();
    scrim->raise();
  }

}  // namespace stencil::gui
