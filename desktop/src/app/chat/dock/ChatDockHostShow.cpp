// ChatDockHost's show half: the chat panel's show and hide slide, Transition's edge picture over the window's
// ground, and the hover resync once the slide is done. Browser twin: ui/chat/panel/openState.js and
// chat/touch.css for the clocks.
#include "ChatDockHost.hpp"
#include "ChatFullscreen.hpp"
#include "NarrowLayout.hpp"
#include "WindowActions.hpp"
#include "../../../support/modal/modalReveal.hpp"
#include "chatSlideClocks.hpp"
#include "mainWindowShared.hpp"   // pinAndRaiseDust
#include "windowMotion.hpp"
#include "ChatDock.hpp"
#include "theme.hpp"   // CHAT_PAGE_GAP_PX
#include "../../../support/genie/GenieGhost.hpp"   // support::genie::flightEase
#include "../../../support/genie/SurfaceCover.hpp"
#include "../../../support/motion/DisintegrateOverlay.hpp"
#include "../../../support/modal/hoverResync.hpp"
#include <QGraphicsOpacityEffect>
#include <QMainWindow>

namespace stencil::gui {

  namespace {
    // Sliding pours the docked chat on the window flight's own lengths, as the browser's (chat/touch.css).
    int chatPourMs(bool shouldShow) { return shouldShow ? support::genie::OPEN_MS : support::genie::CLOSE_MS; }
    // Transition opens on the browser's reveal, 0.51 s (animations/overlay/overlays.css chatReveal*), not the dust clock.
    constexpr int CHAT_REVEAL_IN_MS = 510;
    int chatOpenMs() {
      return support::motionMode() == support::MotionMode::TRANSITION ? CHAT_REVEAL_IN_MS : chatSlideClocks().inMs;
    }
  }  // namespace

  bool ChatDockHost::revealDockedChat(bool shouldShow, const std::function<void(int)>& pin, int full) {
    if (!support::isTransitionMotionOk() || !chatDock()) return false;
    ChatDock* dock = chatDock();
    const Qt::DockWidgetArea area = w.dockWidgetArea(dock);
    if (shouldShow) {
      pin(full);   // photographed at the extent it opens to; the caller pins the start before a paint
      hooks.settleFoldLayout();
    }
    const QPixmap shot = w.grab(QRect(dock->mapTo(&w, QPoint(0, 0)), dock->size()));
    if (shot.isNull()) return false;
    freezeChatBody(area != Qt::TopDockWidgetArea && area != Qt::BottomDockWidgetArea);
    chatCover = groundCover(dock);   // the slide's end (stopChatAnim) hands it back
    // Transition's docked chat as it stands open, held to its edge over the ground while the space slides
    // (browser chatReveal*: a clip over the panel in place, which never re-lays its cards).
    support::genie::edgeCover(chatCover, shot, area);
    return true;
  }

  // The toolbar slid with the chat's space under a still pointer: the icon that was pressed lost the pointer unheard.
  void ChatDockHost::settleChatHover() {
    support::dropStaleHover(hooks.buttonForAction(hooks.acts->chat));
    support::resyncHover(&w);
  }

  // Hands the dock back its own paint the instant the motes are gone: the flight's clock starts before the
  // slide's, and waiting for the slide left a beat drawing neither. Idempotent: stopChatAnim repeats it.
  void ChatDockHost::dropChatVeil() {
    delete chatCover.data();
    thawChatBody();
    if (!chatVeil) return;
    if (chatDock() && chatDock()->graphicsEffect() == chatVeil) chatDock()->setGraphicsEffect(nullptr);
    chatVeil = nullptr;
  }

  int ChatDockHost::pageGap() const { return fullscreen().active ? 0 : CHAT_PAGE_GAP_PX; }

  bool ChatDockHost::chatStandsAt(Qt::DockWidgetArea edge) const {
    return fullscreen().active && chatDock() && chatDock()->isVisible() && !chatDock()->isFloating() && w.dockWidgetArea(chatDock()) == edge;
  }

  void ChatDockHost::stopChatAnim() {
    // An INTERRUPTED slide never runs its completion, so "leaving" is released here too.
    chatClosing = false;
    ++chatPourRun;
    releaseMoveRoom();
    if (chatDock()) chatDock()->setClosing(false);
    dropChatVeil();
    if (chatGapless && chatDock()) {   // the gap back beside the dock, the space it stood at unchanged
      const Qt::DockWidgetArea at = w.dockWidgetArea(chatDock());
      const bool isHoriz = at != Qt::TopDockWidgetArea && at != Qt::BottomDockWidgetArea;
      chatExtentPin(isHoriz)(std::max(0, (isHoriz ? chatDock()->width() : chatDock()->height()) - pageGap()));
      setChatGapless(false);
    }
    if (!chatAnim) return;
    chatAnim->stop();
    chatAnim->deleteLater();
    chatAnim = nullptr;
    restoreChatFloor();   // a stopped slide hands back the natural constraints
  }

  void ChatDockHost::restoreChatFloor() {
    if (!chatDock() || chatAnim) return;
    chatDock()->setMinimumWidth(chatNaturalMin.width());
    chatDock()->setMaximumWidth(QWIDGETSIZE_MAX);
    chatDock()->setMinimumHeight(chatNaturalMin.height());
    chatDock()->setMaximumHeight(QWIDGETSIZE_MAX);
  }

  // Floating = its own window: no dock edge to slide from; it flies out of the toolbar icon like a dialog.
  void ChatDockHost::flyFloatingChat(bool shouldShow) {
    QWidget* icon = hooks.buttonForAction(hooks.acts->chat);
    if (shouldShow) {
      support::veilForReveal(*chatDock());
      chatDock()->show();
      support::revealWindow(*chatDock(), icon, chatRevealFrom);
      return;
    }
    chatClosing = true;
    chatDock()->setClosing(true);
    {
      const ScopedMotionPace pace(chatCompactShowing() ? POPUP_PACE : 1.0);
      support::dismissWindow(*chatDock(), icon);   // hides at once; the ghost flies
    }
    chatClosing = false;
    chatDock()->setClosing(false);
  }

  // No motion: shown or hidden where it stands, with what the slide's end would have done (its extent, the caret).
  void ChatDockHost::setChatShownAtOnce(bool shouldShow, bool caret) {
    chatDock()->setVisible(shouldShow);
    stopChatAnim();   // no animation follows to release the pinned extent — do it now
    if (shouldShow && !tearingDown() && !chatDock()->isFloating()) {
      const Qt::DockWidgetArea at = w.dockWidgetArea(chatDock());
      const bool isHoriz = at != Qt::TopDockWidgetArea && at != Qt::BottomDockWidgetArea;
      const int full = chatOpenExtent(chatRestoreExtent[isHoriz], isHoriz);
      w.resizeDocks({chatDock()}, {full}, isHoriz ? Qt::Horizontal : Qt::Vertical);
    }
    if (!tearingDown()) { if (shouldShow && caret) chatDock()->focusInput(); settleChatHover(); }
  }

  // The chat slide runs chatOpenMs() in and chatCloseMs() out, pinned min==max on every frame so QMainWindow's
  // own layout passes cannot override the extent; released at the end so the dock stays user-resizable.
  void ChatDockHost::setChatShown(bool shouldShow, bool shouldAnimate, bool caret) {
    if (!chatDock()) return;
    if (shouldShow) fitChatOpening();
    if (support::motionReduced()) shouldAnimate = false;   // `none`: a plain show/hide, as the browser's
    const bool wasVisible = chatDock()->isVisible();
    // Closed while unseen (away in fullscreen): no flight out of a panel that is not there.
    if (!shouldShow && !wasVisible) { stopChatAnim(); chatDock()->hide(); return; }
    stopChatAnim();  // re-entrancy: a second toggle mid-slide wins outright
    if (shouldShow) {
      chatClosing = false;
      chatDock()->setClosing(false);
    }
    // A full open re-docks to the area the popover displaced (browser restoreFromCompact parity).
    if (shouldShow && chatDock()->isFloating() && chatCompactPopover) {
      setChatCompactPopover(false);
      w.addDockWidget(chatCompactPrevArea, chatDock());
      chatDock()->setFloating(false);
    }
    if (shouldShow && narrow() && narrow()->chatModal()) narrow()->formChatModal();   // a narrow window's modal pops in
    if (!tearingDown() && shouldAnimate && chatDock()->isFloating() && shouldShow != wasVisible) {
      flyFloatingChat(shouldShow);
      return;
    }
    if (tearingDown() || chatDock()->isFloating() || !shouldAnimate) { setChatShownAtOnce(shouldShow, caret); return; }
    const ScopedMotionPace pace(shouldShow ? SIDE_CHAT_OPEN_PACE : SIDE_CHAT_CLOSE_PACE);   // a side chat's slide and motes
    const Qt::DockWidgetArea area = w.dockWidgetArea(chatDock());
    const bool isHoriz = area != Qt::TopDockWidgetArea && area != Qt::BottomDockWidgetArea;
    const auto extent = [this, isHoriz] {
      return isHoriz ? chatDock()->width() : chatDock()->height();
    };
    const auto pin = chatSpacePin(area);   // lengths below are the whole space: the dock and its page gap
    if (!shouldShow && wasVisible && extent() > 80) chatRestoreExtent[isHoriz] = extent();
    const int gap = pageGap(), full = chatOpenExtent(chatRestoreExtent[isHoriz], isHoriz) + gap;
    // Interrupting a hide: grow from where it actually is.
    const int from = shouldShow ? (wasVisible && extent() + gap < full ? extent() + gap : 0) : extent() + gap;
    // Fullscreen and unpinned it lies over the picture: its room opens at once under the picture it covers, and on
    // leaving it goes at once while its motes fly (the picture under it keeps its place, OverlayScrollArea).
    const bool atOnce = fullscreen().active && fullscreen().chat && fullscreen().chat->overCanvas() && support::isDustMotionOk();
    const int to = shouldShow ? full : 0;
    // The dust flight and the slide run one clock (chat/panel.js), and leaving is the quicker
    // of the two. Shown BEFORE it is measured: a HIDDEN dock contributes no space to the layout.
    const int slideMs = shouldShow ? chatOpenMs() : chatCloseMs();
    fsBefore = atOnce && shouldShow ? w.grab() : QPixmap();
    if (shouldShow) chatDock()->show();
    const bool wasPoured = pourDockedChat(shouldShow, chatPourMs(shouldShow), pin, shouldShow ? full : from, shouldShow ? from : to);
    const bool wasRevealed = !wasPoured && revealDockedChat(shouldShow, pin, full);
    QPointer<gui::DisintegrateOverlay> dustFx =
        wasPoured || wasRevealed ? nullptr : chatSurfaceFlight(area, /*shouldGather=*/shouldShow, slideMs, pin, shouldShow ? full : from);
    fsBefore = QPixmap();
    if (atOnce && dustFx) {
      if (shouldShow) pin(full); else chatDock()->hide();
    } else if (wasPoured || wasRevealed) {
      setChatGapless(true);   // photographed at rest; from here the gap slides with it
      pin(from);
      hooks.settleFoldLayout();   // its first paint shows the start, never the open layout the pictures were taken at
    } else if (shouldShow) {
      pin(from);
    }
    // A dock mid-slide is already "away" for results: it stays isVisible() for the whole slide.
    if (!shouldShow) { chatClosing = true; chatDock()->setClosing(true); }
    const support::genie::SpaceClock space = support::genie::spaceClock(shouldShow || !wasPoured, wasPoured ? chatPourMs(shouldShow) : slideMs);
    chatAnim = startExtentSlide(&w, atOnce && dustFx && shouldShow ? full : from, to, space.ms,   // the dust flight's clock
                                 pinAndRaiseDust(pin, dustFx), [this, shouldShow, caret] {
                                   stopChatAnim();  // releases the pinned constraints
                                   if (!shouldShow) chatDock()->hide();
                                   // Caret after the slide, so the animation's layout work does not steal focus.
                                   if (shouldShow && caret) chatDock()->focusInput();
                                   settleChatHover();   // the toolbar slid under a still pointer
                                 },
                                 // Close eases OUT (InOutQuad): OutCubic front-loads the collapse and reads as a slam.
                                 wasPoured ? support::genie::flightEase(shouldShow)
                                        : shouldShow ? QEasingCurve::OutCubic : QEasingCurve::InOutQuad,
                                 space.delayMs);
  }

}  // namespace stencil::gui
