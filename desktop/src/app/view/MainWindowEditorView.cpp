// The seam the editor view (EditorView.hpp) reaches the window through: the rows it shows or folds, the zoom
// and page reads it steps by, and the parts whose chrome follows a fold.
#include "MainWindow.hpp"
#include "Notifications.hpp"
#include "RemoteSyncController.hpp"

namespace stencil::gui {

  EditorView::Hooks MainWindow::viewSeam() {
    EditorView::Hooks h;
    h.acts = &acts;
    h.projectHost = &projectHost;
    h.settings = &settings;
    h.tools = &tools;
    h.units = &units;
    h.chatDockHost = &parts.chatDockHost;
    h.dockChrome = &parts.dockChrome;
    h.fullscreen = &parts.fullscreen;
    h.toolbarBuilder = &parts.toolbarBuilder;
    h.toolbarsShown = &toolbarsShown;
    h.tearingDown = [this] { return tearingDown; };
    h.canvas = [this] { return canvas; };
    h.editor = [this] { return editor; };
    h.notify = [this] { return notify.data(); };
    h.scroll = [this] { return scroll; };
    h.status = [this] { return status; };
    h.remoteSync = [this] { return remoteSync.get(); };
    h.currentPageDimensions = [this] { return currentPageDimensions(); };
    h.fitToWindow = [this] { fitToWindow(); };
    h.onSelectionChanged = [this] { onSelectionChanged(); };
    h.pageCoords = [this](double imageX, double imageY) { return pageCoords(imageX, imageY); };
    h.pageSizeValue = [this] { return pageSizeValue(); };
    h.persistSettings = [this] { persistSettings(); };
    h.positionOverlayArrows = [this] { positionOverlayArrows(); };
    h.reserveImageInfoHeight = [this] { reserveImageInfoHeight(); };
    h.setZoom = [this](double scale, bool syncCombo, bool reveal) { setZoom(scale, syncCombo, reveal); };
    h.spinControlsPill = [this](bool animate) { spinControlsPill(animate); };
    h.unitFormat = [this] { return unitFormat(); };
    h.updateStatusIdle = [this] { updateStatusIdle(); };
    h.viewerRefusal = [this](bool say) { return viewerRefusal(say); };
    return h;
  }

}  // namespace stencil::gui
