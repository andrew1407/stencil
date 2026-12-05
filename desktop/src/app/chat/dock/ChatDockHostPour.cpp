// ChatDockHost's pictures: Sliding's pour of the docked chat, its body frozen under the cover, the dust flight that
// rides its slide, the extent and space pins the slides drive and the page gap they carry. Browser twin:
// ui/chat/panel/openState.js and ui/motion/control/chatFx.js.
#include "ChatDockHost.hpp"
#include "ChatDock.hpp"
#include "WindowActions.hpp"
#include "pourEdges.hpp"
#include "windowMotion.hpp"
#include "../../../support/theme/faceSwap.hpp"
#include "../../../support/motion/DisintegrateOverlay.hpp"
#include "../../../support/genie/GenieGhost.hpp"
#include "../../../support/genie/SurfaceCover.hpp"
#include "theme.hpp"   // CHAT_PAGE_GAP_PX

#include <QGraphicsOpacityEffect>
#include <QLayout>
#include <QMainWindow>
#include <QScrollArea>
#include <algorithm>

namespace stencil::gui {

  bool ChatDockHost::pourDockedChat(bool shouldShow, int ms, const std::function<void(int)>& pin, int full, int shut) {
    if (!support::isSlideMotionOk() || !chatDock()) return false;
    ChatDock* dock = chatDock();
    const Qt::DockWidgetArea area = w.dockWidgetArea(dock);
    // The icon read once, where it stands with the space shut (browser genieIn / landingOf): re-read, it rode the slide.
    pin(shut);
    hooks.settleFoldLayout();
    QWidget* icon = hooks.buttonForAction(hooks.acts->chat);
    const QRect home = icon && icon->isVisible() ? globalRectOf(icon) : edgePoint(QRect(w.mapToGlobal(QPoint(0, 0)), w.size()), area);
    pin(full);   // photographed at the extent it opens to, or leaves from
    hooks.settleFoldLayout();
    const QPixmap shot = windowShot(w, dock);
    const QRect at(dock->mapToGlobal(QPoint(0, 0)), dock->size());
    if (shot.isNull() || !at.isValid()) return false;
    freezeChatBody(area != Qt::TopDockWidgetArea && area != Qt::BottomDockWidgetArea);   // at the photographed extent
    // An open goes back to its shut extent before the ghost maps: mapping a window flushes this one, and blinked the open layout.
    if (shouldShow) {
      pin(shut);
      hooks.settleFoldLayout();
    }
    chatCover = groundCover(dock);   // the slide's end (stopChatAnim) hands it back
    const int run = ++chatPourRun;
    const auto land = [this, run, shouldShow] { if (shouldShow && run == chatPourRun) dropChatVeil(); };
    if (support::genie::fly(&w, shot, at, home, shouldShow, /*asWindow=*/true, land, ms)) return true;
    dropChatVeil();
    return false;
  }

  // Under its cover the chat's body holds its photographed extent (the dock clips it) and paints nothing: no re-wrap a frame.
  void ChatDockHost::freezeChatBody(bool isHorizontal) {
    QWidget* body = chatDock()->widget();
    if (!body) return;
    chatFrozenBody = body;
    if (isHorizontal) body->setFixedWidth(body->width());
    else body->setFixedHeight(body->height());
    for (QWidget* part : {chatDock()->titleBarWidget(), body}) if (part) part->setUpdatesEnabled(false);
  }

  void ChatDockHost::thawChatBody() {
    QWidget* body = chatFrozenBody.data();
    chatFrozenBody = nullptr;
    if (!body) return;
    body->setMinimumSize(0, 0);
    body->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    for (QWidget* part : {chatDock() ? chatDock()->titleBarWidget() : nullptr, body}) if (part) part->setUpdatesEnabled(true);
  }

  QPointer<gui::DisintegrateOverlay> ChatDockHost::chatSurfaceFlight(
      Qt::DockWidgetArea area, bool shouldGather, int ms, const std::function<void(int)>& pin, int full) {
    if (!chatDock()) return nullptr;
    QWidget* dustHost = chatDock()->window();
    if (!dustHost || !support::isDustMotionOk()) return nullptr;
    pin(full);
    // A dock is placed by the WINDOW's layout: without this the picture was measured at the
    // hidden dock's stale geometry, and the motes assembled a whole chat below where it lands.
    if (QLayout* l = w.layout()) l->activate();
    const QPixmap snap = chatDock()->grab();
    const QRect picture(chatDock()->mapTo(dustHost, QPoint(0, 0)), chatDock()->size());
    pin(shouldGather ? 0 : full);   // gather starts empty; a scatter leaves from the settled size
    QPointer<gui::DisintegrateOverlay> fx = gui::DisintegrateOverlay::overSurface(
        snap, picture, dustHost, dockAwayPoint(picture, area), shouldGather, ms, chatDock()->palette().color(QPalette::WindowText));
    // The dock stays veiled for the WHOLE flight and stopChatAnim hands over at its end: it still slides while
    // the motes settle, and an early reveal showed the panel's text twice, one copy off the other.
    if (fx) {
      if (shouldGather && !fsBefore.isNull()) { chatCover = support::genie::besideCover(&w, hooks.scroll(), area, fsBefore); fx->raise(); }
      else chatVeil = gui::veilBehindDust(chatDock());
      // At the overlay's own end, never the slide's, and its own veil only: a move's leaving cloud unveiled the arriving chat.
      const QPointer<QObject> mine(chatCover ? static_cast<QObject*>(chatCover.data()) : chatVeil.data());
      QObject::connect(fx, &QObject::destroyed, chatDock(), [this, mine] {
        if (mine && (mine == chatCover.data() || mine == chatVeil.data())) dropChatVeil();
      });
    }
    return fx;
  }

  std::function<void(int)> ChatDockHost::chatExtentPin(bool isHorizontal) {
    return [this, isHorizontal](int v) {
      if (isHorizontal) chatDock()->setFixedWidth(v);
      else chatDock()->setFixedHeight(v);
    };
  }

  std::function<void(int)> ChatDockHost::chatSpacePin(Qt::DockWidgetArea area) {
    const auto pin = chatExtentPin(area != Qt::TopDockWidgetArea && area != Qt::BottomDockWidgetArea);
    return [this, pin](int space) { pin(chatGapless ? space : std::max(0, space - pageGap())); };
  }

  // The window's own separator, 0 while a covered chat slide carries the page gap in its extent (shell.qss
  // [chatGapless]): the space opens from 0 and shuts to 0 with no 10 px snap, as the browser's one padding.
  void ChatDockHost::setChatGapless(bool isOn) {
    if (chatGapless == isOn) return;
    chatGapless = isOn;
    w.setProperty("chatGapless", isOn);
    gui::repolish(&w, /*styleChange=*/true);   // QMainWindow re-reads its separator extent
  }

}  // namespace stencil::gui
