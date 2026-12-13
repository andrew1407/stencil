// The seam the console part (ConsoleHost.hpp) reaches the window through.
#include "MainWindow.hpp"
#include "ChatPlanTarget.hpp"
#include "DataExportController.hpp"
#include "LogoHoverFx.hpp"
#include "Notifications.hpp"
#include "PairController.hpp"

namespace stencil::gui {

  ConsoleHost::Hooks MainWindow::consoleSeam() {
    ConsoleHost::Hooks h;
    h.window = this;
    h.settings = &settings;
    h.acts = &acts;
    h.projects = &projectHost;
    h.remote = &remote;
    h.popover = &parts.popover;
    h.canvas = [this] { return canvas; };
    h.notify = [this] { return notify.data(); };
    h.chat = [this] { return chatSession.get(); };
    h.dataExport = [this] { return dataExport.get(); };
    h.pairing = [this] { return pairing.get(); };
    h.planTarget = [this] { return std::make_shared<ChatPlanTarget>(*this); };
    h.buttonForAction = [this](QAction* act) { return buttonForAction(act); };
    h.paintingDark = [this] { return parts.theme.paintingDark(); };
    h.cycleAccent = [this] { parts.theme.cycleAccentPreset(); };
    h.previewAccent = [this](const QString& key) { parts.theme.previewAccent(key); };
    h.endAccentPreview = [this] { parts.theme.endAccentPreview(); };
    h.fullscreen = [this] { return parts.fullscreen.state.active; };
    h.leaveFullscreen = [this] { parts.fullscreen.toggleFullscreen(); };
    h.applySettings = [this](const Settings& s, bool persist) { applySettings(s, persist); };
    h.applyLaunchOptions = [this](const LaunchOptions& o) { applyLaunchOptions(o); };
    h.viewerRefusal = [this] { return viewerRefusal(); };
    h.pageSizeValue = [this] { return pageSizeValue(); };
    h.pageCm = [this] {
      const core::PageSize p = currentPageDimensions();
      return QSizeF(p.width, p.height);
    };
    h.applyPageFit = [this](const QString& fit, const QString& anchor) { parts.view.applyPageFit(fit, anchor); };
    h.openImageDialog = [this](bool startBlank) { parts.sourceOpener.openImageDialog(startBlank); };
    h.confirmBlankOverServer = [this] { return parts.sourceOpener.confirmBlankOverServer(); };
    h.createBlankImage = [this](const QColor& c, int width, int height) { parts.sourceOpener.createBlankImage(c, width, height); };
    h.holdPlanGate = [this] { return parts.scriptHost.holdPlanGate(); };
    h.ensureConnections = [this] { return ensureConnections(); };
    h.warnInsecureConnections = [this] { warnInsecureConnections(); };
    h.coverChrome = [this](bool on) {
      showCovered = on;
      if (tools.logoFx) asLogoFx(tools.logoFx)->standDown(on);
      parts.dockChrome.positionPanelGrip();
      parts.dockChrome.positionChatEdge();
    };
    return h;
  }

}  // namespace stencil::gui
