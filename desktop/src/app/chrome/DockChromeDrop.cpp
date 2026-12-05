#include "MainWindow.hpp"
#include "DockChrome.hpp"
#include "DockZonesOverlay.hpp"
#include "theme.hpp"

#include <QMenuBar>
#include <QStatusBar>

// The edge bands a chat drag drops on (browser chat/panel/api.js openAt); where the drop puts the chat
// is ChatDockHostDrop.cpp.

namespace stencil::gui {

  void DockChrome::showChatDockZones(std::function<bool()> stillDragging) {
    if (!hooks.overlays->dockZones) hooks.overlays->dockZones = new DockZonesOverlay(&w);
    // The bands span the window's dock region (between the menu bar and the status bar): the
    // toolbars are the editor's, inside it, so a top band runs above them.
    QRect target = w.rect();
    int top = 0;
    if (w.menuBar() && w.menuBar()->isVisible())
      top = qMax(top, w.menuBar()->geometry().bottom() + 1);
    int bottom = w.height() - 1;
    // findChild, not statusBar(): the accessor lazily creates a status bar, and this window
    // keeps none.
    if (auto* sb = w.findChild<QStatusBar*>(); sb && sb->isVisible())
      bottom = qMin(bottom, sb->geometry().top() - 1);
    if (bottom > top) {
      target.setTop(top);
      target.setBottom(bottom);
    }
    static_cast<DockZonesOverlay*>(hooks.overlays->dockZones)->beginDrag(
        themePalette(resolveDark(hooks.settings->themeMode), hooks.settings->accentColor).accent,
        target, std::move(stillDragging));
  }
}  // namespace stencil::gui
