// The seam the source opener (SourceOpener.hpp) reaches the window through: the project and document state a
// load fills, the window's media loader, the controllers a load hands on to, and the window's own load steps.
#include "MainWindow.hpp"
#include "ChatSessionController.hpp"
#include "DataExportController.hpp"
#include "Notifications.hpp"
#include "PairController.hpp"
#include "ProjectTitleController.hpp"
#include "RemoteSyncController.hpp"
#include "StencilFileSync.hpp"

#include <QImage>
#include <QJsonObject>

namespace stencil::gui {

  SourceOpener::Hooks MainWindow::sourceOpenerSeam() {
    SourceOpener::Hooks h;
    h.acts = &acts;
    h.overlays = &overlays;
    h.projectHost = &projectHost;
    h.remote = &remote;
    h.settings = &settings;
    h.units = &units;
    h.popover = &parts.popover;
    h.mediaLoader = &mediaLoader;
    h.tearingDown = [this] { return tearingDown; };
    h.canvas = [this] { return canvas; };
    h.notify = [this] { return notify.data(); };
    h.chatSession = [this] { return chatSession.get(); };
    h.dataExport = [this] { return dataExport.get(); };
    h.pairing = [this] { return pairing.get(); };
    h.projectTitle = [this] { return projectTitle.get(); };
    h.remoteSync = [this] { return remoteSync.get(); };
    h.stencilSync = [this] { return stencilSync.get(); };
    h.applyImageFilter = [this](const QString& mode, bool asUndoStep) { applyImageFilter(mode, asUndoStep); };
    h.applyTheme = [this](bool keyed) { applyTheme(keyed); };
    h.decodeForCanvas = [this](std::function<QImage()> decode, std::function<void(const QImage&)> adopt,
                               std::function<void()> dropped) {
      decodeForCanvas(std::move(decode), std::move(adopt), std::move(dropped));
    };
    h.execMaybePopover = [this](QDialog& dlg, QAction* opener) { return execMaybePopover(dlg, opener); };
    h.fitToWindow = [this] { fitToWindow(); };
    h.loadImageWithLayout = [this](const QImage& img, const QJsonObject& layout, const QByteArray& bytes,
                                   const QString& ext) { loadImageWithLayout(img, layout, bytes, ext); };
    h.pageSizeValue = [this] { return pageSizeValue(); };
    h.persistSettings = [this] { persistSettings(); };
    h.playImageArrival = [this] { playImageArrival(); };
    h.refreshActions = [this] { refreshActions(); };
    h.saveSessionNow = [this] { saveSessionNow(); };
    h.viewerRefusal = [this](bool say) { return viewerRefusal(say); };
    return h;
  }

}  // namespace stencil::gui
