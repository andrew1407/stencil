// The seams the three builders (ActionsBuilder, MenuBuilder, ToolbarBuilder) reach the window through: the
// structs they fill, the parts they wire, and the window's own steps their controls call.
#include "MainWindow.hpp"
#include "DataExportController.hpp"
#include "Notifications.hpp"
#include "PairController.hpp"
#include "ProjectTitleController.hpp"
#include "StencilFileSync.hpp"

namespace stencil::gui {

  ActionsBuilder::Hooks MainWindow::actionsBuilderSeam() {
    ActionsBuilder::Hooks h;
    h.acts = &acts;
    h.held = &held;
    h.keys = &keys;
    h.overlays = &overlays;
    h.parts = &parts;
    h.projectHost = &projectHost;
    h.settings = &settings;
    h.canvas = [this] { return canvas; };
    h.chatDock = [this] { return chatDock; };
    h.notify = [this] { return notify.data(); };
    h.scroll = [this] { return scroll; };
    h.dataExport = [this] { return dataExport.get(); };
    h.pairing = [this] { return pairing.get(); };
    h.projectTitle = [this] { return projectTitle.get(); };
    h.stencilSync = [this] { return stencilSync.get(); };
    h.applyImageFilter = [this](const QString& mode, bool asUndoStep) { applyImageFilter(mode, asUndoStep); };
    h.buttonForAction = [this](QAction* act) { return buttonForAction(act); };
    h.openChatCompact = [this](QWidget* anchor) { openChatCompact(anchor); };
    h.openCropDialog = [this] { openCropDialog(); };
    h.openPairDialog = [this] { parts.pair.openDialog(); };
    h.persistSettings = [this] { persistSettings(); };
    h.refreshActions = [this] { refreshActions(); };
    h.saveSessionNow = [this] { saveSessionNow(); };
    h.setActionTip = [this](QAction* a, const QString& desc) { setActionTip(a, desc); };
    h.setPanelShown = [this](bool show, bool animate) { setPanelShown(show, animate); };
    return h;
  }

  MenuBuilder::Hooks MainWindow::menuBuilderSeam() {
    MenuBuilder::Hooks h;
    h.acts = &acts;
    h.ctxMenu = &ctxMenu;
    h.parts = &parts;
    h.projectHost = &projectHost;
    h.settings = &settings;
    h.units = &units;
    h.applySettings = [this](const Settings& s, bool persist) { applySettings(s, persist); };
    h.persistSettings = [this] { persistSettings(); };
    h.scheduleAutosave = [this] { scheduleAutosave(); };
    h.setActionTip = [this](QAction* a, const QString& desc) { setActionTip(a, desc); };
    return h;
  }

  ToolbarBuilder::Hooks MainWindow::toolbarBuilderSeam() {
    ToolbarBuilder::Hooks h;
    h.acts = &acts;
    h.ctxMenu = &ctxMenu;
    h.nameBar = &nameBar;
    h.overlays = &overlays;
    h.parts = &parts;
    h.projectHost = &projectHost;
    h.settings = &settings;
    h.tools = &tools;
    h.units = &units;
    h.showCovered = &showCovered;
    h.tearingDown = [this] { return tearingDown; };
    h.canvas = [this] { return canvas; };
    h.editor = [this] { return editor; };
    h.notify = [this] { return notify.data(); };
    h.scroll = [this] { return scroll; };
    h.selectedLineBar = [this] { return selectedLineBar; };
    h.selPanel = [this] { return selPanel; };
    h.zoom = [this] { return zoom; };
    h.dataExport = [this] { return dataExport.get(); };
    h.projectTitle = [this] { return projectTitle.get(); };
    h.applyImageFilter = [this](const QString& mode, bool asUndoStep) { applyImageFilter(mode, asUndoStep); };
    h.applyTintColor = [this](const QColor& color, bool asUndoStep) { applyTintColor(color, asUndoStep); };
    h.buttonForAction = [this](QAction* act) { return buttonForAction(act); };
    h.fitToWindow = [this] { fitToWindow(); };
    h.persistSettings = [this] { persistSettings(); };
    h.updateColorSwatch = [this](QToolButton* btn, const QColor& color) { updateColorSwatch(btn, color); };
    h.viewerRefusal = [this](bool say) { return viewerRefusal(say); };
    return h;
  }

}  // namespace stencil::gui
