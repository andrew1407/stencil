#include "../../support/modal/hoverResync.hpp"
#include "MainWindow.hpp"
#include "iconInline.hpp"
#include "mainWindowShared.hpp"
#include "chatSlideClocks.hpp"
#include "PanelSlide.hpp"
#include "toolbarMetrics.hpp"
#include "windowMotion.hpp"
#include "../../support/genie/GenieGhost.hpp"   // support::genie::flightEase
#include "SelectionPanel.hpp"
#include "../../support/motion/DisintegrateOverlay.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "ControlsPill.hpp"
#include "iconSet.hpp"
#include "ChatDock.hpp"
#include "ChatSessionController.hpp"
#include "Notifications.hpp"
#include "tipContent.hpp"

#include <QLayout>
#include <QPalette>
#include <QTimer>

#include <algorithm>
#include <cmath>

// The side panel's show/hide slide, the floating re-open chevron and the Controls pill that pairs with it;
// the chat's compact popover is ChatDockHost's.

namespace stencil::gui {

  // QMainWindow overrides a dock's maximumWidth during layout, so pin min == max
  // (setFixedWidth) each frame and release the constraint at the end.
  void MainWindow::setPanelShown(bool show, bool animate) {
    if (!selPanel) return;
    support::dropHoversInside(show ? static_cast<QWidget*>(tools.panelReopenBtn) : selPanel);   // it slides from a still pointer
    support::holdHoversOff(selPanel, !show);   // on its way out, nothing in it lights again till it hides
    if (narrow && narrow->foldStacked(show, animate)) return;   // stacked under the canvas, it folds up instead
    if (support::motionReduced()) animate = false;   // `none`: no fold, no slide
    const bool settled = !panelSlide.anim;   // a width read mid-slide is not one the user chose
    if (panelSlide.anim) { panelSlide.anim->stop(); panelSlide.anim->deleteLater(); panelSlide.anim = nullptr; }
    parts.dockChrome.releasePanelVeil();   // an interrupted flight must never leave the panel invisible
    if (!show && settled && selPanel->isVisible() && selPanel->width() > 120)
      panelSlide.restoreWidth = selPanel->width();
    const int full = panelSlide.restoreWidth > 120 ? panelSlide.restoreWidth : panelSlide.DEFAULT_WIDTH;
    // The two chevrons read as one toggle, turned here so Alt+X and the View menu turn it too.
    const PanelFoldClocks& clocks = panelFoldClocks();
    const int spinMs = animate ? (show ? clocks.panelInMs : clocks.panelOutMs) : 0;
    if (show) spinIcon(tools.panelReopenBtn, "chevron-left", support::skinTraits().hasNeonGlyphs ? painted.iconColor : palette().color(QPalette::WindowText),
                       PANEL_TOGGLE_GLYPH, 0, 180, spinMs);
    else selPanel->spinCollapseChevron(0, 180, spinMs);
    auto finish = [this, show, full] {
      parts.dockChrome.releasePanelVeil();
      selPanel->setMinimumWidth(panelSlide.MIN_WIDTH);
      selPanel->setMaximumWidth(QWIDGETSIZE_MAX);
      if (show) editor->resizeDocks({selPanel}, {full}, Qt::Horizontal);   // the layout's own record, or it drifts a pixel a cycle
      else selPanel->hide();
      panelSlide.anim = nullptr;
      parts.dockChrome.positionPanelGrip();
      parts.dockChrome.updatePanelReopenButton();
    };
    const int slideMs = show ? clocks.panelInMs : clocks.panelOutMs;
    int from, to;
    QPointer<gui::DisintegrateOverlay> dustFx;
    bool poured = false;   // Sliding: the picture pours from the chevron while the width slides
    if (show) {
      // Fullscreen: it comes in over the picture, which it wears until its motes or its picture land.
      parts.dockChrome.fsBefore = parts.fullscreen.state.active && animate ? grab() : QPixmap();
      selPanel->show();
      // Photographed at the OPEN width; the slide starts from 1px, not 0 - at exactly zero Qt treats
      // the split's anchor pane as vacated and drops the panel out of the layout tree.
      if (animate) poured = parts.dockChrome.pourPanel(true, full, slideMs);
      if (animate && !poured) dustFx = parts.dockChrome.panelSurfaceFlight(/*gather=*/true, clocks.dustInMs, full);
      selPanel->setFixedWidth(1);
      from = 1; to = full;
    }
    else {
      from = selPanel->width() > 0 ? selPanel->width() : full;
      if (animate) poured = parts.dockChrome.pourPanel(false, full, slideMs);
      if (animate && !poured) dustFx = parts.dockChrome.panelSurfaceFlight(/*gather=*/false, clocks.dustOutMs, from);
      to = 0;
    }
    if (animate && !poured && !dustFx) parts.dockChrome.slidePanelCard(show, full, from);
    parts.dockChrome.fsBefore = QPixmap();
    if (!animate) { selPanel->setFixedWidth(to); finish(); return; }
    if (parts.fullscreen.state.active && dustFx && !show) selPanel->hide();   // its motes are its leaving: the picture under it shows at once
    // Fullscreen, poured: the space opens at once under the ground-coloured cover and shuts as the picture
    // lands, so the canvas beside it is never re-laid per frame.
    if (parts.fullscreen.state.active && (poured || dustFx)) { from = to = show ? full : from; selPanel->setFixedWidth(from); }
    // The canvas' right inset rides the width, so the canvas lands on the reopen chevron's band rather
    // than running past it and snapping back: shut, the inset stands in for the separator and the sliver.
    const bool right = editor->dockWidgetArea(selPanel) != Qt::LeftDockWidgetArea;
    const int shut = show ? from : to;
    const int shutInset = parts.fullscreen.state.active ? CENTRAL_SIDE_MARGIN
                                    : CANVAS_RIGHT_MARGIN_COLLAPSED - (right ? DOCK_SEPARATOR_PX + shut : 0);
    const auto insetAt = [shut, full, shutInset](int v) {
      const double open = std::clamp(double(v - shut) / std::max(1, full - shut), 0.0, 1.0);
      return int(std::lround(shutInset + (CENTRAL_SIDE_MARGIN - shutInset) * open));
    };
    const support::genie::SpaceClock space = support::genie::spaceClock(show || !poured, slideMs);
    panelSlide.anim = startExtentSlide(
        this, from, to, space.ms,
        pinAndRaiseDust([this, insetAt](int v) {
          selPanel->setFixedWidth(v); parts.dockChrome.rideCardSlide(v);
          parts.dockChrome.setCanvasRightInset(insetAt(v));
        }, dustFx),
        finish, poured ? support::genie::flightEase(show) : panelSlideEase(), space.delayMs);
    // The start pose, laid out now: the first tick is a frame away, and the grab left the canvas at the open width.
    parts.dockChrome.setCanvasRightInset(insetAt(from));
    if (centralLayout) centralLayout->activate();
    if (QLayout* l = editor->layout()) l->activate();
    parts.dockChrome.positionPanelGrip();
  }

  void MainWindow::openChatCompact(QWidget* anchor) { parts.chatDockHost.openChatCompact(anchor); }

  bool MainWindow::chatCompactShowing() const { return parts.chatDockHost.chatCompactShowing(); }

  // Browser parity: `#toggle-controls .ic` spins half a turn on the fold's curve.
  void MainWindow::spinControlsPill(bool animate) {
    const qreal to = (acts.toolbars && !acts.toolbars->isChecked()) ? 180.0 : 0.0;
    if (tools.controlsPill) setTipBase(tools.controlsPill, to > 0.0 ? "Show controls" : "Hide controls");
    if (tools.pillSpinAnim) { tools.pillSpinAnim->stop(); tools.pillSpinAnim->deleteLater(); tools.pillSpinAnim = nullptr; }
    if (!animate || qFuzzyCompare(tools.pillChevronDeg + 1.0, to + 1.0)) {
      tools.pillChevronDeg = to;
      positionOverlayArrows();
      return;
    }
    const PanelFoldClocks& fold = panelFoldClocks();
    tools.pillSpinAnim = startExtentSlide(
        this, qRound(tools.pillChevronDeg), qRound(to), to > 0.0 ? fold.slideOutMs : fold.slideInMs,
        [this](int v) { tools.pillChevronDeg = v; positionOverlayArrows(); },
        [this] { tools.pillSpinAnim = nullptr; });
  }

  void MainWindow::positionOverlayArrows() {
    parts.dockChrome.syncToastInset();
    parts.dockChrome.positionChatEdge();
    if (tools.controlsPill) {
      // ONE glyph, turned: 0° is ↑, 180° is ↓; the pill paints it in the label's left padding so the button shrink-wraps the word.
      // A neon skin lights it in the sheet's own colour (tiles.css #toggle-controls), the pill's ButtonText.
      auto* pill = static_cast<ControlsPill*>(tools.controlsPill);
      const QColor key = support::skinLook().keyGlyph(pill);   // a skin's tile ink (feelstencil's white on the accent)
      const QColor ic = key.isValid() ? key
                        : support::skinTraits().hasNeonGlyphs || support::skinTraits().hasSlotPill ? QColor() : palette().color(QPalette::WindowText);
      if (const double lift = support::skinTraits().pillGlyphLift; lift > 0)
        pill->setGlyph(tools.pillChevronDeg, themedIcon(QStringLiteral("chevron-up"), ic, 16), ic, 16, lift);
      else pill->setChevron(tools.pillChevronDeg, ic, PILL_CHEVRON);
    }
    parts.dockChrome.updatePanelReopenButton();
  }

  ChatAppliers::Hooks MainWindow::chatAppliersSeam() {
    return {this, &parts.popover, &remote, &settings, &projectHost, [this] { return canvas; },
            [this] { return chatSession.get(); }, [this] { return notify.data(); },
            [this] { return buildStencilBytes(); }, [this] { refreshActions(); }};
  }

}  // namespace stencil::gui
