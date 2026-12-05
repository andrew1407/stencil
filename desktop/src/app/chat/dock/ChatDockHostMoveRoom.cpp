// ChatDockHost's room for a chat moving between edges under Sliding and Neon: the edge it left gives its space back
// as the edge it takes opens, one slide, while the pour carries its picture. Browser twin: chat/dock.js arriveMoved,
// where the body's two paddings ease at once.
#include "ChatDockHost.hpp"
#include "ChatDock.hpp"
#include "windowMotion.hpp"

#include <QDockWidget>
#include <QMainWindow>

namespace stencil::gui {

  // An empty dock standing where the chat left, as wide as the room it still holds: the window lays it out as it did
  // the chat, so the editor and its toolbars move by the same rules.
  void ChatDockHost::setMoveRoom(Qt::DockWidgetArea side, int px) {
    if (!moveRoom) {
      moveRoom = new QDockWidget(&w);
      moveRoom->setObjectName(QStringLiteral("chatMoveRoom"));
      moveRoom->setFeatures(QDockWidget::NoDockWidgetFeatures);
      moveRoom->setTitleBarWidget(new QWidget(moveRoom));
      moveRoom->setWidget(new QWidget(moveRoom));
      w.addDockWidget(side, moveRoom, Qt::Vertical);
      moveRoom->show();
    }
    if (side == Qt::LeftDockWidgetArea || side == Qt::RightDockWidgetArea) moveRoom->setFixedWidth(px);
    else moveRoom->setFixedHeight(px);
  }

  void ChatDockHost::releaseMoveRoom() {
    if (!moveRoom) return;
    w.removeDockWidget(moveRoom);
    moveRoom->deleteLater();
    moveRoom = nullptr;
  }

  void ChatDockHost::slideChatRoom(Qt::DockWidgetArea from, int leftRoom, Qt::DockWidgetArea to, int full, int ms) {
    setChatGapless(true);   // the new edge's gap opens inside its space, from 0 ([chatGapless])
    const bool isHoriz = to != Qt::TopDockWidgetArea && to != Qt::BottomDockWidgetArea;
    freezeChatBody(isHoriz);   // squeezed to 0 a body re-wrapped its words tall and grew the window; stopChatAnim thaws it
    const auto open = chatSpacePin(to);
    const int room = full + pageGap();
    const auto apply = [this, from, leftRoom, open, room](int k) {
      setMoveRoom(from, leftRoom - leftRoom * k / 1000);   // gapless: no separator of its own either
      open(room * k / 1000);
    };
    apply(0);
    hooks.settleFoldLayout();   // at once, the editor's own rows too: the ghost window about to map flushes this layout
    chatAnim = startExtentSlide(&w, 0, 1000, ms, apply, [this, full, isHoriz] {
      stopChatAnim();
      w.resizeDocks({chatDock()}, {full}, isHoriz ? Qt::Horizontal : Qt::Vertical);
    }, QEasingCurve::InOutCubic);
  }

}  // namespace stencil::gui
