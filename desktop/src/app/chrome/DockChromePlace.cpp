// DockChrome's placement half: the canvas inset and the side panel's floating re-open chevron. Browser twin:
// mainContent.js.
#include "MainWindow.hpp"
#include "DockChrome.hpp"
#include "mainWindowShared.hpp"
#include "toolbarMetrics.hpp"
#include "windowMotion.hpp"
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

}  // namespace stencil::gui
