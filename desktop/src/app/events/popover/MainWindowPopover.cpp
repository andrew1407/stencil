// The seam the popover controller (PopoverController.hpp) reaches the window through, and the
// window's own exec / dismiss, which hand the dialog to it.
#include "MainWindow.hpp"
#include "LogoHoverFx.hpp"

namespace stencil::gui {

  PopoverController::Hooks MainWindow::popoverSeam() {
    PopoverController::Hooks h;
    h.window = this;
    h.acts = &acts;
    h.chatDock = [this] { return chatDock; };
    h.logoButton = [this] { return tools.logoBtn; };
    h.openChatCompact = [this](QWidget* anchor) { openChatCompact(anchor); };
    h.chatCompactShowing = [this] { return chatCompactShowing(); };
    h.buttonForAction = [this](QAction* act) { return buttonForAction(act); };
    h.commitAccent = [this](const QString& key) { parts.theme.commitAccent(key); };
    h.altHeldForTest = [this] { return tools.altHeldForTest; };
    h.holdLogoHover = [this](QWidget* overlay) {
      if (tools.logoFx) asLogoFx(tools.logoFx)->holdWhile(overlay);
    };
    return h;
  }

  int MainWindow::execMaybePopover(QDialog& dlg, QAction* opener) { return parts.popover.exec(dlg, opener); }

  void MainWindow::dismissPopover() { parts.popover.dismiss(); }

}  // namespace stencil::gui
