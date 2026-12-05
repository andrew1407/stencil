// The seam fullscreen (FullscreenMode.hpp) reaches the window through: the rows, the panel, the canvas
// and the chrome it hides, fits and gives back.
#include "MainWindow.hpp"

#include <QVariantAnimation>
#include <QVBoxLayout>

namespace stencil::gui {

  FullscreenMode::Hooks MainWindow::fullscreenSeam() {
    FullscreenMode::Hooks h;
    h.window = this;
    h.acts = &acts;
    h.tools = &tools;
    h.panelSlide = &panelSlide;
    h.painted = &painted;
    h.scroll = [this] { return scroll; };
    h.selPanel = [this] { return selPanel; };
    h.canvas = [this] { return canvas; };
    h.editor = [this]() -> QWidget* { return editor; };
    h.centralLayout = [this]() -> QLayout* { return centralLayout; };
    h.edgeReveal = [this] { return settings.fsEdgeReveal; };
    h.setPanelShown = [this](bool show, bool animate) { setPanelShown(show, animate); };
    h.setToolbarsShown = [this](bool show, bool animate) { parts.view.setToolbarsShown(show, animate); };
    h.setToolbarsVisible = [this](bool on) { parts.view.setToolbarsVisible(on); };
    h.slideBars = [this](const QList<QToolBar*>& bars, bool show) { parts.view.animateBarsHeight(bars, show); };
    h.stopBarsSlide = [this] {
      QVariantAnimation*& barsAnim = parts.view.barsAnim;
      if (barsAnim) { barsAnim->stop(); barsAnim->deleteLater(); barsAnim = nullptr; }
    };
    h.releaseBarsVeils = [this] { parts.dockChrome.releaseBarsVeils(); };
    h.settleFoldLayout = [this] { parts.dockChrome.settleFoldLayout(); };
    h.updatePanelReopenButton = [this] { parts.dockChrome.updatePanelReopenButton(); };
    h.positionOverlayArrows = [this] { positionOverlayArrows(); };
    h.refreshNarrow = [this] { if (narrow) narrow->refresh(); };
    h.setZoom = [this](double scale) { setZoom(scale); };
    h.toolIconColor = [this](QAction* a) { return toolButtonIconColor(a, painted.iconColor); };
    h.setActionTip = [this](QAction* a, const QString& desc) { setActionTip(a, desc); };
    return h;
  }

}  // namespace stencil::gui
