// Fullscreen's edge-hover reveal: the rows, the panel and an unpinned chat come in from their edges as the pointer
// moves, and go once it leaves their keep zones (browser fullscreen/triggers.js, zones.js).
#include "FullscreenMode.hpp"
#include "../../chrome/windowMotion.hpp"   // foldOutMs
#include "SelectionPanel.hpp"
#include "OverlayScrollArea.hpp"
#include "theme.hpp"
#include "iconDrag.hpp"
#include "ChatFullscreen.hpp"

#include <QApplication>
#include <QCursor>
#include <QMainWindow>
#include <QPointer>
#include <QScrollArea>
#include <QToolBar>

namespace stencil::gui {

  // Edge-hover reveal with hysteresis: a wide "keep" zone once shown stops flicker.
  void FullscreenMode::fsHoverTick() {
    if (!state.active) return;
    QMainWindow& w = *hooks.window;
    // A control dragged out of a revealed row keeps the rows up until its drop (browser fullscreen/layer.js).
    if (support::anyIconDragActive()) {
      if (state.tickAfterDrag) return;
      state.tickAfterDrag = true;
      support::afterIconDrag([this, alive = QPointer<QMainWindow>(&w)] {
        if (!alive) return;
        state.tickAfterDrag = false;
        fsHoverTick();
      });
      return;
    }
    // A popup a revealed row opened (a combo's list, a menu) holds every surface as it stands: the pointer on a list
    // hanging below the keep band slid its row away under it (browser fullscreen/panels.js stripOpened).
    if (QApplication::activePopupWidget()) return;
    QScrollArea* scroll = hooks.scroll();
    SelectionPanel* selPanel = hooks.selPanel();
    const QPoint p = w.mapFromGlobal(state.pointer.value_or(QCursor::pos()));
    const QSize win = w.size();
    if (!FullscreenController::cursorInside(p, win)) return;
    static_cast<OverlayScrollArea*>(scroll)->noteRest();   // before this move's reveals take room from the canvas
    // Off the tracked targets (fs.barsShown), not isVisible(): a hiding bar stays visible until its slide ends.
    int tbBottom = 0;
    for (QToolBar* b : state.bars)
      if (b->isVisible()) tbBottom = std::max(tbBottom, b->mapTo(&w, QPoint(0, b->height())).y());
    const int panelW = selPanel->isVisible() ? selPanel->width() : 0;
    const int panelLeft = selPanel->mapTo(&w, QPoint(0, 0)).x();   // a chat docked past it moves it in from the edge
    const bool isOverPanel = state.panelShown && panelW > 0 && p.x() >= panelLeft - DOCK_SEPARATOR_PX && p.x() <= panelLeft + panelW;
    const int canvasLeft = scroll->mapTo(&w, QPoint(0, 0)).x(), canvasRight = canvasLeft + scroll->width();
    // A dialog up (the browser's modal overlay covers its triggers) or Visuals' edge reveals off: nothing reveals.
    const bool still = QApplication::activeModalWidget() != nullptr || !hooks.edgeReveal();
    // A pinned chat on top moves the band to its foot; beside the panel, the pointer on it holds the panel up.
    const FsChat chat = state.chat ? state.chat->edge() : FsChat{};
    // Past the panel's right edge is the chat docked there, flying in with it or not: on it the pointer holds them.
    const int panelRight = panelW > 0 ? selPanel->mapTo(&w, QPoint(selPanel->width(), 0)).x() : canvasRight;
    const bool overChat = chat.side == FsChat::Side::RIGHT && (((chat.pinned || chat.shown) && chat.rect.contains(p)) || p.x() > panelRight);
    const int edgeTop = chat.pinned && chat.side == FsChat::Side::TOP ? chat.rect.bottom() + 1 : (state.inWindow ? 0 : FullscreenController::REVEAL_TOP);
    const bool wantTb = !still && !state.barsGoing() && state.wantBars(p, tbBottom, isOverPanel, canvasLeft, canvasRight, edgeTop);

    // A 10px band, kept by the panel (never under a third of the window); inside the shown rows the side bands are
    // theirs: no panel or side chat comes in from there (browser zones.js shownUnder).
    const bool inRows = state.barsShown && p.y() < tbBottom;
    const bool wantPnl = !still && !state.panelGoing() && (state.panelShown || !inRows) && state.wantPanel(p, win, panelW, panelRight, overChat);
    const bool tbMoves = wantTb != state.barsShown, pnlMoves = wantPnl != state.panelShown;
    if (tbMoves && !wantTb) state.barsLeaving.setRemainingTime(foldOutMs(true));
    if (pnlMoves && !wantPnl) state.panelLeaving.setRemainingTime(foldOutMs(false));
    state.barsShown = wantTb; state.panelShown = wantPnl;
    // An unpinned chat and the rows or the panel it comes with move as one picture (ChatFullscreen::flyGroup).
    const bool chatHeld = inRows && state.chat && chat.side != FsChat::Side::TOP && state.chat->isAway();
    const FsChat::Side flown = state.chat && !still && !chatHeld ? state.chat->follow(p, win, wantTb, wantPnl, tbMoves, pnlMoves) : FsChat::Side::NONE;
    if (tbMoves && flown != FsChat::Side::TOP) hooks.slideBars(state.bars, wantTb);   // reuse the pill's smooth height slide
    if (pnlMoves && flown != FsChat::Side::RIGHT) hooks.setPanelShown(wantPnl, true);
  }

}  // namespace stencil::gui
