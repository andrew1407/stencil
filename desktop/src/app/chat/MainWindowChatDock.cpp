#include "MainWindow.hpp"
#include "iconInline.hpp"
#include "mainWindowShared.hpp"
#include "chatSlideClocks.hpp"
#include "PanelSlide.hpp"
#include "toolbarMetrics.hpp"
#include "windowMotion.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "ControlsPill.hpp"
#include "iconSet.hpp"
#include "ChatDock.hpp"
#include "ChatSessionController.hpp"
#include "Notifications.hpp"
#include "tipContent.hpp"

#include <QPalette>
#include <QTimer>

// The side panel's show/hide (its slide is DockChrome::slidePanel), the floating re-open chevron and the Controls
// pill that pairs with it; the chat's compact popover is ChatDockHost's.

namespace stencil::gui {

  void MainWindow::setPanelShown(bool show, bool animate) { parts.dockChrome.slidePanel(show, animate); }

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
