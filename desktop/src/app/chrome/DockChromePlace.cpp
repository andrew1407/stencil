// DockChrome's placement half: the side panel's show/hide slide, the canvas inset, the panel's floating re-open
// chevron and Transition's card picture riding the slide. Browser twins: mainContent.js, panel/coordFold.js.
#include "MainWindow.hpp"
#include "DockChrome.hpp"
#include "mainWindowShared.hpp"
#include "toolbarMetrics.hpp"
#include "windowMotion.hpp"
#include "cardSlide.hpp"
#include "pourEdges.hpp"
#include "../../support/motionPrefs.hpp"
#include "SelectionPanel.hpp"
#include "iconInline.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "../../support/modal/hoverResync.hpp"
#include "../../support/genie/GenieGhost.hpp"   // support::genie::flightEase
#include "../../support/motion/DisintegrateOverlay.hpp"
#include "NarrowLayout.hpp"
#include "PanelSlide.hpp"
#include "PaintedTheme.hpp"
#include "ToolbarControls.hpp"
#include "FullscreenMode.hpp"

#include <QLayout>
#include <QPalette>
#include <QScrollArea>

#include <algorithm>
#include <cmath>

namespace stencil::gui {

  // QMainWindow overrides a dock's maximumWidth during layout, so pin min == max
  // (setFixedWidth) each frame and release the constraint at the end.
  void DockChrome::slidePanel(bool show, bool animate) {
    SelectionPanel* selPanel = hooks.selPanel();
    if (!selPanel) return;
    support::dropHoversInside(show ? static_cast<QWidget*>(hooks.tools->panelReopenBtn) : selPanel);   // it slides from a still pointer
    support::holdHoversOff(selPanel, !show);   // on its way out, nothing in it lights again till it hides
    if (hooks.narrow() && hooks.narrow()->foldStacked(show, animate)) return;   // stacked under the canvas, it folds up instead
    if (support::motionReduced()) animate = false;   // `none`: no fold, no slide
    const bool settled = !hooks.panelSlide->anim;   // a width read mid-slide is not one the user chose
    if (hooks.panelSlide->anim) { hooks.panelSlide->anim->stop(); hooks.panelSlide->anim->deleteLater(); hooks.panelSlide->anim = nullptr; }
    releasePanelVeil();   // an interrupted flight must never leave the panel invisible
    if (!show && settled && selPanel->isVisible() && selPanel->width() > 120)
      hooks.panelSlide->restoreWidth = selPanel->width();
    const int full = hooks.panelSlide->restoreWidth > 120 ? hooks.panelSlide->restoreWidth : hooks.panelSlide->DEFAULT_WIDTH;
    // The two chevrons read as one toggle, turned here so Alt+X and the View menu turn it too.
    const PanelFoldClocks& clocks = panelFoldClocks();
    const int spinMs = animate ? (show ? clocks.panelInMs : clocks.panelOutMs) : 0;
    if (show) spinIcon(hooks.tools->panelReopenBtn, "chevron-left", support::skinTraits().hasNeonGlyphs ? hooks.painted->iconColor : w.palette().color(QPalette::WindowText), PANEL_TOGGLE_GLYPH, 0, 180, spinMs);
    else selPanel->spinCollapseChevron(0, 180, spinMs);
    auto finish = [this, show, full, selPanel] {
      releasePanelVeil();
      selPanel->setMinimumWidth(hooks.panelSlide->MIN_WIDTH);
      selPanel->setMaximumWidth(QWIDGETSIZE_MAX);
      if (show) hooks.editor()->resizeDocks({selPanel}, {full}, Qt::Horizontal);   // the layout's own record, or it drifts a pixel a cycle
      else selPanel->hide();
      hooks.panelSlide->anim = nullptr;
      positionPanelGrip();
      updatePanelReopenButton();
    };
    const int slideMs = show ? clocks.panelInMs : clocks.panelOutMs;
    int from, to;
    QPointer<gui::DisintegrateOverlay> dustFx;
    bool poured = false;   // Sliding: the picture pours from the chevron while the width slides
    if (show) {
      // Fullscreen: it comes in over the picture, which it wears until its motes or its picture land.
      fsBefore = hooks.fullscreen->state.active && animate ? w.grab() : QPixmap();
      selPanel->show();
      // Photographed at the OPEN width; the slide starts from 1px, not 0 - at exactly zero Qt treats
      // the split's anchor pane as vacated and drops the panel out of the layout tree.
      if (animate) poured = pourPanel(true, full, slideMs);
      if (animate && !poured) dustFx = panelSurfaceFlight(/*gather=*/true, clocks.dustInMs, full);
      selPanel->setFixedWidth(1);
      from = 1; to = full;
    }
    else {
      from = selPanel->width() > 0 ? selPanel->width() : full;
      if (animate) poured = pourPanel(false, full, slideMs);
      if (animate && !poured) dustFx = panelSurfaceFlight(/*gather=*/false, clocks.dustOutMs, from);
      to = 0;
    }
    if (animate && !poured && !dustFx) slidePanelCard(show, full, from);
    fsBefore = QPixmap();
    if (!animate) { selPanel->setFixedWidth(to); finish(); return; }
    if (hooks.fullscreen->state.active && dustFx && !show) selPanel->hide();   // its motes are its leaving: the picture under it shows at once
    // Fullscreen, poured: the space opens at once under the ground-coloured cover and shuts as the picture
    // lands, so the canvas beside it is never re-laid per frame.
    if (hooks.fullscreen->state.active && (poured || dustFx)) { from = to = show ? full : from; selPanel->setFixedWidth(from); }
    // The canvas' right inset rides the width, so the canvas lands on the reopen chevron's band rather
    // than running past it and snapping back: shut, the inset stands in for the separator and the sliver.
    const bool right = hooks.editor()->dockWidgetArea(selPanel) != Qt::LeftDockWidgetArea;
    const int shut = show ? from : to;
    const int shutInset = hooks.fullscreen->state.active ? CENTRAL_SIDE_MARGIN
                                    : CANVAS_RIGHT_MARGIN_COLLAPSED - (right ? DOCK_SEPARATOR_PX + shut : 0);
    const auto insetAt = [shut, full, shutInset](int v) {
      const double open = std::clamp(double(v - shut) / std::max(1, full - shut), 0.0, 1.0);
      return int(std::lround(shutInset + (CENTRAL_SIDE_MARGIN - shutInset) * open));
    };
    const support::genie::SpaceClock space = support::genie::spaceClock(show || !poured, slideMs);
    hooks.panelSlide->anim = startExtentSlide(
        &w, from, to, space.ms,
        pinAndRaiseDust([this, insetAt, selPanel](int v) {
          selPanel->setFixedWidth(v); rideCardSlide(v);
          setCanvasRightInset(insetAt(v));
        }, dustFx),
        finish, poured ? support::genie::flightEase(show) : panelSlideEase(), space.delayMs);
    // The start pose, laid out now: the first tick is a frame away, and the grab left the canvas at the open width.
    setCanvasRightInset(insetAt(from));
    if (hooks.centralLayout()) hooks.centralLayout()->activate();
    if (QLayout* l = hooks.editor()->layout()) l->activate();
    positionPanelGrip();
  }

  void DockChrome::positionPanelReopenButton() {
    if (!hooks.tools->panelReopenBtn) return;
    // Flush to the EDITOR's right edge (a right-docked chat sits outside it) at scroll's top: canvas
    // and panel sit below the SAME dock stack, so the Y already matches.
    const int y = (hooks.scroll() ? hooks.scroll()->mapTo(&w, QPoint(0, 0)).y() : 0) + PANEL_TOGGLE_TOP;
    const int right = hooks.editor() ? hooks.editor()->mapTo(&w, QPoint(hooks.editor()->width(), 0)).x() : w.width();
    // Inside a skin's page inset too, or it stood that much further from the canvas than the browser's rail.
    const int inset = PANEL_TOGGLE_INSET + (hooks.fullscreen->state.active ? 0 : support::skinTraits().pagePadPx);
    hooks.tools->panelReopenBtn->move(right - hooks.tools->panelReopenBtn->width() - inset, y);
  }

  void DockChrome::setCanvasRightInset(int right) {
    if (!hooks.centralLayout()) return;
    if (hooks.fullscreen->state.active) right = 0;   // fullscreen's canvas meets the window edge (FullscreenMode::fitCanvasToWindow)
    QMargins m = hooks.centralLayout()->contentsMargins();
    if (m.right() == right) return;
    m.setRight(right);
    hooks.centralLayout()->setContentsMargins(m);
  }

  void DockChrome::updatePanelReopenButton() {
    if (!hooks.tools->panelReopenBtn) return;
    // isHidden(), not isVisible(): called from the constructor before the window is shown, where isVisible() is false for every child.
    const bool shouldShowBtn = hooks.selPanel() && hooks.selPanel()->isHidden() && !hooks.fullscreen->state.active;
    hooks.tools->panelReopenBtn->setVisible(shouldShowBtn);
    // The WIDE margin only while the chevron floats over the canvas; CENTRAL_SIDE_MARGIN is the panel-open default.
    // A panel slide in flight owns it (setPanelShown), or each frame's resize would snap it back.
    if (!hooks.panelSlide->anim) setCanvasRightInset(shouldShowBtn ? CANVAS_RIGHT_MARGIN_COLLAPSED : CENTRAL_SIDE_MARGIN);
    if (shouldShowBtn) {
      // Back to 0°.
      const QColor ink = support::skinTraits().hasNeonGlyphs ? hooks.painted->iconColor : w.palette().color(QPalette::WindowText);
      spinIcon(hooks.tools->panelReopenBtn, "chevron-left", ink,   // a neon skin's glyph is its neon
               PANEL_TOGGLE_GLYPH, 0, 0, 0);
      positionPanelReopenButton();
      hooks.tools->panelReopenBtn->raise();
    }
    positionChatEdge();
    positionPanelGrip();   // the grip is the reopen chevron's dual: shown while the panel is
  }

  bool DockChrome::slidePanelCard(bool shouldShow, int full, int from) {
    auto* panel = hooks.selPanel();
    if (support::motionFlow() != support::MotionMode::TRANSITION || support::motionReduced() || !panel
        || hooks.fullscreen->state.active) return false;
    if (shouldShow) { panel->setFixedWidth(full); settleFoldLayout(); }   // photographed as it will stand
    const QRect card = panelCard();
    const QPixmap whole = windowShot(w, panel);
    const qreal k = whole.devicePixelRatio();
    const QPixmap shot = whole.copy(QRectF(QPointF(card.topLeft()) * k, QSizeF(card.size()) * k).toRect());
    const QPoint at = panel->mapTo(hooks.editor(), card.topLeft());
    const int left = at.x() - card.left();
    if (shouldShow) panel->setFixedWidth(from);   // back to where the slide starts, once measured open
    if (shot.isNull() || !card.isValid()) return false;
    delete cardSlide.data();
    cardRight = hooks.editor()->dockWidgetArea(panel) != Qt::LeftDockWidgetArea;
    const int open = shouldShow ? full : from;
    cardAnchor = cardRight ? left + open : left;
    cardOff = cardRight ? card.left() : open - card.left();
    cardSlide = new CardSlide(hooks.editor(), shot, QRect(at, card.size()));
    rideCardSlide(from);
    return true;
  }

  void DockChrome::rideCardSlide(int width) {
    if (cardSlide) cardSlide->ride(cardRight ? cardAnchor - width + cardOff : cardAnchor + width - cardOff);
  }

}  // namespace stencil::gui
