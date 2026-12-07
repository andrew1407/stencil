// DockChrome's placement half: the canvas inset, the side panel's floating re-open chevron and Transition's
// card picture riding the panel's slide. Browser twins: mainContent.js, panel/coordFold.js.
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

#include <QLayout>
#include <QScrollArea>

namespace stencil::gui {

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
