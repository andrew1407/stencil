// The seam a plan target (ChatPlanTarget.hpp) reaches its window through: the editor state the ops edit, the
// parts whose appliers they share, and the window's own steps. One is built per target, so any caller holding
// only the window makes one.
#include "ChatPlanTarget.hpp"
#include "MainWindow.hpp"
#include "ChatSessionController.hpp"
#include "DataExportController.hpp"
#include "Notifications.hpp"
#include "ProjectTitleController.hpp"

#include <QJsonObject>

namespace stencil::gui {

  ChatPlanTarget::ChatPlanTarget(MainWindow& w) : ChatPlanTarget(w, w.planTargetSeam()) {}

  ChatPlanTarget::Hooks MainWindow::planTargetSeam() {
    ChatPlanTarget::Hooks h;
    h.acts = &acts;
    h.nameBar = &nameBar;
    h.projectHost = &projectHost;
    h.remote = &remote;
    h.settings = &settings;
    h.tools = &tools;
    h.units = &units;
    h.chatAppliers = &parts.chatAppliers;
    h.chatDockHost = &parts.chatDockHost;
    h.console = &parts.console;
    h.popover = &parts.popover;
    h.sourceOpener = &parts.sourceOpener;
    h.styleControls = &parts.styleControls;
    h.view = &parts.view;
    h.canvas = [this] { return canvas; };
    h.chatDock = [this] { return chatDock; };
    h.notify = [this] { return notify.data(); };
    h.chatSession = [this] { return chatSession.get(); };
    h.dataExport = [this] { return dataExport.get(); };
    h.projectTitle = [this] { return projectTitle.get(); };
    h.applyImageFilter = [this](const QString& mode, bool asUndoStep) { applyImageFilter(mode, asUndoStep); };
    h.applySettings = [this](const Settings& s, bool persist) { applySettings(s, persist); };
    h.applyTintColor = [this](const QColor& color, bool asUndoStep) { applyTintColor(color, asUndoStep); };
    h.ensureConnections = [this] { return ensureConnections(); };
    h.fitToWindow = [this] { fitToWindow(); };
    h.loadImageWithLayout = [this](const QImage& img, const QJsonObject& layout, const QByteArray& bytes,
                                   const QString& ext) { loadImageWithLayout(img, layout, bytes, ext); };
    h.onSelectionChanged = [this] { onSelectionChanged(); };
    h.pageSizeValue = [this] { return pageSizeValue(); };
    h.persistSettings = [this] { persistSettings(); };
    h.refreshActions = [this] { refreshActions(); };
    h.setZoom = [this](double scale, bool syncCombo, bool reveal) { setZoom(scale, syncCombo, reveal); };
    h.unitFormat = [this] { return unitFormat(); };
    h.updateColorSwatch = [this](QToolButton* btn, const QColor& color) { updateColorSwatch(btn, color); };
    h.updateImageSizeInfo = [this] { updateImageSizeInfo(); };
    h.viewerRefusal = [this](bool say) { return viewerRefusal(say); };
    return h;
  }

}  // namespace stencil::gui
