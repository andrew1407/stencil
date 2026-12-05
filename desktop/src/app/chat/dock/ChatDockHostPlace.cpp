// ChatDockHost's placement half: docking and floating the chat, and the pour that moves it between edges.
// Browser twin: chat/dock.js arriveMoved for the chat's moves.
#include "ChatDockHost.hpp"
#include "../../../support/modal/modalReveal.hpp"
#include "WindowActions.hpp"
#include "mainWindowShared.hpp"   // pinAndRaiseDust
#include "windowMotion.hpp"
#include "ChatDock.hpp"
#include "../../../support/dockGrip.hpp"   // DockEdgeOverlay
#include "../../../support/genie/GenieGhost.hpp"
#include "../../../support/genie/SurfaceCover.hpp"
#include "ChatFullscreen.hpp"

#include <QLayout>
#include <QMainWindow>

namespace stencil::gui {

  // The window's own background under a chat pouring in or out, photographed once per flight (user report;
  // the browser shows the page through the space it opens).
  QWidget* ChatDockHost::groundCover(QWidget* surface) {
    QPixmap ground(w.size() * w.devicePixelRatioF());
    ground.setDevicePixelRatio(w.devicePixelRatioF());
    ground.fill(w.palette().color(QPalette::Window));
    w.render(&ground, QPoint(), QRegion(), QWidget::DrawWindowBackground);   // its own paint only, no child
    return support::genie::groundCover(surface, ground);
  }

  // Sliding's re-dock (browser chat/dock.js arriveMoved → genieIn): the chat takes its new edge and its picture pours
  // there out of the box it left, while the old edge's room closes as the new one opens (slideChatRoom).
  void ChatDockHost::pourChatMove(Qt::DockWidgetArea area, const std::function<void()>& place) {
    ChatDock* dock = chatDock();
    const QRect left(dock->mapToGlobal(QPoint(0, 0)), dock->size());
    const Qt::DockWidgetArea from = w.dockWidgetArea(dock);
    const int extent = from == Qt::TopDockWidgetArea || from == Qt::BottomDockWidgetArea ? left.height() : left.width();
    const bool wasHoriz = from != Qt::TopDockWidgetArea && from != Qt::BottomDockWidgetArea;
    if (extent > 80) chatRestoreExtent[wasHoriz] = extent;   // its own axis remembers the size it had
    place();
    const bool isHoriz = area != Qt::TopDockWidgetArea && area != Qt::BottomDockWidgetArea;
    // Within the window's room, never a pin: a fixed extent past it grew the window instead.
    hooks.settleFoldLayout();
    w.resizeDocks({dock}, {chatOpenExtent(chatRestoreExtent[isHoriz], isHoriz)}, isHoriz ? Qt::Horizontal : Qt::Vertical);
    hooks.settleFoldLayout();
    const QPixmap shot = w.grab(QRect(dock->mapTo(&w, QPoint(0, 0)), dock->size()));
    const QRect at(dock->mapToGlobal(QPoint(0, 0)), dock->size());
    if (shot.isNull() || !at.isValid() || !left.isValid()) return;
    slideChatRoom(from, extent + pageGap(), area, chatOpenExtent(chatRestoreExtent[isHoriz], isHoriz), support::genie::OPEN_MS);
    chatCover = groundCover(dock);
    const int run = ++chatPourRun;
    const auto land = [this, run] { if (run == chatPourRun) delete chatCover.data(); };   // the room's slide ends the rest
    // Its own window, composited by the system: a child ghost re-painted the whole window under it every frame.
    if (!support::genie::fly(&w, shot, at, left, /*isOpening=*/true, /*asWindow=*/true, land, support::genie::OPEN_MS))
      delete chatCover.data();
    if (DockEdgeOverlay* edge = hooks.chatEdge()) edge->setHot(false);
    hooks.positionChatEdge();   // the edge it now holds: the dock signals fired while it still had the old box
    hooks.syncToastInset();
  }

  // The chat is the WINDOW's only dock: every side runs the full edge, outside the editor's
  // toolbars and panel, as the browser's fixed-position panel insets the whole page.
  void ChatDockHost::dockChatTo(Qt::DockWidgetArea area) {
    if (!chatDock()) return;
    chatPlaced = true;   // a side the user (or their assistant) picked sticks for the session
    if (fullscreen().chat && fullscreen().chat->moveAway(area)) return;   // unpinned in fullscreen: it leaves, never shown at the new edge
    const auto place = [this, area] {
      w.addDockWidget(area, chatDock());
      chatDock()->setFloating(false);
    };
    // A placement change reads as travel: out of the old edge, in at the new, dusting through
    // chatSurfaceFlight. Skipped when there is nothing on screen to move.
    const bool wasFloating = chatDock()->isFloating();
    // Leaving a deliberate float — remember where it sat so the next one returns there.
    // Never the compact popover's tiny icon-anchored rect (toggleChatFloat guards alike).
    if (wasFloating && !chatCompactShowing()) chatFloatRect = chatDock()->geometry();
    if (tearingDown() || !chatDock()->isVisible() || support::motionReduced()
        || (!wasFloating && w.dockWidgetArea(chatDock()) == area)) {
      place();
      stopChatAnim();   // no animation follows to release the pinned extent — do it now
      return;
    }
    stopChatAnim();
    if (!wasFloating && support::isSlideMotionOk()) { pourChatMove(area, place); return; }
    const bool isHorizNew = area != Qt::TopDockWidgetArea && area != Qt::BottomDockWidgetArea;
    const auto growIn = [this, isHorizNew, area] {
      const auto pin = chatExtentPin(isHorizNew);
      const int full = chatOpenExtent(chatRestoreExtent[isHorizNew], isHorizNew);
      // chatSurfaceFlight leaves the dock pinned at 0 for a gather — nothing played
      // (no dust) still needs the explicit pin(0) it would otherwise have skipped.
      QPointer<gui::DisintegrateOverlay> dustFx = chatSurfaceFlight(area, /*gather=*/true, 300, pin, full);
      if (!dustFx) pin(0);
      if (QLayout* l = w.layout()) l->activate();   // at once: a frame laid out at the edge's stored size jumped the canvas
      // The layout takes the slide's last extent before the pin goes, or it fell back to its own and the canvas jumped.
      chatAnim = startExtentSlide(&w, 0, full, 300, pinAndRaiseDust(pin, dustFx), [this, full, isHorizNew] {
        w.resizeDocks({chatDock()}, {full}, isHorizNew ? Qt::Horizontal : Qt::Vertical);
        stopChatAnim();
      });
    };
    // Coming back from a FLOAT there is no edge to leave — it just slides in at the
    // side you picked (the browser plays its dock-in slide here too).
    if (wasFloating) {
      place();
      growIn();
      return;
    }
    const Qt::DockWidgetArea from = w.dockWidgetArea(chatDock());
    const bool isHorizFrom = from != Qt::TopDockWidgetArea && from != Qt::BottomDockWidgetArea;
    const int extent = isHorizFrom ? chatDock()->width() : chatDock()->height();
    if (extent > 80) chatRestoreExtent[isHorizFrom] = extent;   // come back at the size it had
    const auto pinFrom = chatExtentPin(isHorizFrom);
    QPointer<gui::DisintegrateOverlay> outFx = chatSurfaceFlight(from, /*gather=*/false, 200, pinFrom, extent);
    chatAnim = startExtentSlide(&w, extent, 0, 200, pinAndRaiseDust(pinFrom, outFx),
                                 [this, place, growIn] {
      stopChatAnim();          // release the pinned extent before re-docking
      place();
      growIn();
    });
  }

  // QDockWidget::setFloating teleports with no animation of its own, so the flight is driven
  // here: chatSurfaceFlight's dust out of / into the icon, then dockChatTo's wasFloating leg.
  void ChatDockHost::toggleChatFloat(const QRect& revealFrom) {
    if (!chatDock() || tearingDown() || !chatDock()->isVisible()) return;
    chatPlaced = true;
    stopChatAnim();
    QWidget* icon = hooks.buttonForAction(hooks.acts->chat);
    // Float on a float already standing plays nothing (browser chat/dock.js); the compact popover docks back.
    if (chatDock()->isFloating() && !chatCompactShowing()) return;
    if (chatDock()->isFloating()) {
      // The compact popover's own tiny, icon-anchored rect must never become the
      // remembered deliberate-float spot — only a shape the user actually adopted.
      if (!chatCompactShowing()) chatFloatRect = chatDock()->geometry();
      setChatCompactPopover(false);   // a deliberate dock is never a popover shape
      {
        const ScopedMotionPace pace(POPUP_PACE);   // the compact popover, the one float that gets here
        support::dismissWindow(*chatDock(), icon);   // hides at once; the ghost/dust flies
      }
      // dockChatTo needs the dock VISIBLE to measure and dust the arrival; still floating, so it
      // re-hides behind the veil at once and never flashes the old floating shape back.
      chatDock()->show();
      dockChatTo(chatCompactPrevArea);
      return;
    }
    const Qt::DockWidgetArea area = w.dockWidgetArea(chatDock());
    if (area != Qt::NoDockWidgetArea) chatCompactPrevArea = area;
    const bool isHoriz = area != Qt::TopDockWidgetArea && area != Qt::BottomDockWidgetArea;
    const auto pin = chatExtentPin(isHoriz);
    const int full = isHoriz ? chatDock()->width() : chatDock()->height();
    // The float grows out of the middle of the window edge it was docked on, a 24px mark, unless the caller names an
    // origin (browser chat/dock.js borderOf).
    const QRect win(w.mapToGlobal(QPoint(0, 0)), w.size());
    const QPoint mid = win.center();
    const QRect wasAt = area == Qt::LeftDockWidgetArea ? QRect(win.left(), mid.y() - 12, 2, 24)
                      : area == Qt::RightDockWidgetArea ? QRect(win.right() - 1, mid.y() - 12, 2, 24)
                      : area == Qt::TopDockWidgetArea ? QRect(mid.x() - 12, win.top(), 24, 2)
                      : QRect(mid.x() - 12, win.bottom() - 1, 24, 2);
    QPointer<gui::DisintegrateOverlay> outFx = chatSurfaceFlight(area, /*gather=*/false, 200, pin, full);
    const auto finishToFloat = [this, icon, from = revealFrom.isValid() ? revealFrom : wasAt] {
      stopChatAnim();
      chatDock()->setFloating(true);
      support::veilForReveal(*chatDock());   // setFloating maps it at once; same turn, so no frame shows
      // setFloating() alone derives the top-level placement from the collapsed 0-width docked
      // geometry, which lands off-screen - pin position AND size (browser chat/panel.js parity).
      chatDock()->setGeometry(chatFloatRect.isValid() ? chatFloatRect : defaultChatFloatRect());
      support::revealWindow(*chatDock(), icon, from);
    };
    // Every moving mode slides the room back, a particle mode whose cloud could not form too (user report: the canvas
    // jumped); under the cloud's veil the page gap slides with it ([chatGapless]). Only no motion floats at once.
    if (support::motionReduced()) { finishToFloat(); return; }
    const int from = outFx ? full + pageGap() : full;
    const auto slidePin = outFx ? chatSpacePin(area) : pin;
    if (outFx) { setChatGapless(true); slidePin(from); }
    chatAnim = startExtentSlide(&w, from, 0, 200, pinAndRaiseDust(slidePin, outFx), finishToFloat);
  }

}  // namespace stencil::gui
