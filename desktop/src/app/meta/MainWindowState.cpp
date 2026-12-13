#include "MainWindow.hpp"
#include "Notifications.hpp"
#include "CanvasWidget.hpp"
#include "ChatPlanTarget.hpp"
#include "ChatSessionController.hpp"
#include "RemoteSyncController.hpp"
#include "SelectionPanel.hpp"
#include "SelectedLineBar.hpp"
#include "StencilFileSync.hpp"
#include "tipContent.hpp"
#include "pageReadout.hpp"

#include <QTimer>
#include <QAction>
#include <QLayout>

// The action and selection syncs that follow a canvas change, the script flyout's way back to its
// row, and an action's rich tooltip, composed the way every toolbar and menu tip is.

namespace stencil::gui {

  void MainWindow::onCanvasChanged() {
    refreshActions();
    parts.console.onCanvasChanged();
    onSelectionChanged();
    scheduleAutosave();
    remoteSync->scheduleRemotePush();   // live co-edit: push the edit to the server for peers
    stencilSync->scheduleAutosave();     // live file sync: auto-save the edit to the linked .stencil
  }

  // Live co-edit push/pull lives in RemoteSyncController (remoteSync); the remote-link state and
  // reentrancy flags stay here.

  void MainWindow::onSelectionChanged() {
    // No image → no points panel, or restored lines float over the empty canvas.
    const bool hasImg = canvas->hasImage();
    const core::Line* line = hasImg ? canvas->panelLine() : nullptr;
    // Same pageCoords converter as the status bar and tooltip; mirrors
    // browser/js/ui/panel/coordTable.js.
    const auto u = unitFormat();
    // The unit rides in the column headings, not every cell (browser: `X cm` / `Y cm`), and tracks
    // the setting with no line on screen.
    selPanel->setUnitLabel(QString::fromStdString(u.label));
    std::vector<SelectionPanel::PageRow> pageRows;
    if (line && canvas->hasImage()) {
      pageRows.reserve(line->points.size());
      for (const auto& p : line->points) {
        const auto page = pageCoords(p.x, p.y);
        pageRows.push_back({model::lengthText(page.x, u), model::lengthText(page.y, u)});
      }
    }
    selPanel->showLine(line, hasImg ? canvas->getSelectedPoint() : -1, pageRows);
    // Dust plays only on the hidden<->visible edge (browser selectionPanel.js wasHidden), never on
    // repopulating.
    const core::Line* editorLine = hasImg ? canvas->selectedLine() : nullptr;
    // A bar whose space is still shutting counts as gone: a selection back opens it from where it stands.
    const bool closing = parts.dockChrome.selectedLineClosing();
    const bool wasBarVisible = selectedLineDock->isVisible() && !closing;
    const bool showBar = editorLine != nullptr;
    selectedLineBar->showLine(editorLine);
    // The Image Size dock's top margin drops to 0 while the bar is up, or the browser's gap doubles; a bar whose
    // space is shutting gives it back once hidden (DockChrome::slideSelectedLineSlot), or the page steps by it.
    if (showBar || !selectedLineDock->isVisible()) parts.dockChrome.setInfoGap(!showBar);
    if (showBar && !wasBarVisible) {
      if (closing) {
        selectedLineBar->setGraphicsEffect(nullptr);
      } else {
        selectedLineDock->setVisible(true);
        // splitDockWidget against a hidden dock does not register, so re-affirm the stack once it is
        // on screen. Idempotent.
        if (tools.imageInfoDock) editor->splitDockWidget(selectedLineDock, tools.imageInfoDock, Qt::Vertical);
        if (QLayout* l = editor->layout()) l->activate();   // the grab must see the shown bar, not a stale one
        parts.dockChrome.dustSelectedLineBarIn();
      }
      parts.dockChrome.slideSelectedLineSlot(true);
    } else if (!showBar && wasBarVisible) {
      parts.dockChrome.dustSelectedLineBarOut();
      parts.dockChrome.slideSelectedLineSlot(false);   // hides the dock once its space has shut
    } else if (!closing) {
      selectedLineDock->setVisible(showBar);
    }
    selPanel->setMultiSelectCount(hasImg ? canvas->selectionCount() : 0);
    if (hasImg) selPanel->setLines(canvas->getLines(), canvas->selectedIndices());
    else selPanel->setLines({}, {});
  }

  // The chain the file dialog took down, back where it was and on the script row. Queued, so
  // the picker's own modal loop is fully unwound before the menu's begins.
  void MainWindow::reopenScriptFlyout() {
    if (ctxMenu.menuAt.isNull() || !canvas || !canvas->hasImage()) return;
    ctxMenu.reopenScriptPending = true;
    const QPoint at = ctxMenu.menuAt;
    QTimer::singleShot(0, this, [this, at] { parts.canvasMenu.showContextMenu(at); });
  }

  void MainWindow::setActionTip(QAction* a, const QString& desc) {
    // tipContent keeps "desc (shortcut)" + the disabled reason composed (browser composeControlTitle).
    setTipBase(a, desc);
  }

  HoverTip::Hooks MainWindow::hoverTipSeam() {
    HoverTip::Hooks h;
    h.window = this;
    h.canvas = [this] { return canvas; };
    h.tooltip = [this] { return overlays.tooltip; };
    h.settings = &settings;
    h.page = {[this] { return currentPageDimensions(); }, [this](double x, double y) { return pageCoords(x, y); },
              [this] { return unitFormat(); }};
    return h;
  }

  ScriptHost::Hooks MainWindow::scriptHostSeam() {
    ScriptHost::Hooks h;
    h.window = this;
    h.acts = &acts;
    h.ctxMenu = &ctxMenu;
    h.settings = &settings;
    h.canvas = [this] { return canvas; };
    h.notify = [this] { return notify.data(); };
    h.planRunning = [this] { return tearingDown || !chatSession ? nullptr : &chatSession->planRunning; };
    h.planTarget = [this] { return std::make_shared<ChatPlanTarget>(*this); };
    h.execPopover = [this](QDialog& dlg, QAction* opener) { return execMaybePopover(dlg, opener); };
    h.reopenScriptFlyout = [this] { reopenScriptFlyout(); };
    h.refreshAfterEdit = [this] {
      refreshActions();
      onSelectionChanged();
      updateImageSizeInfo();
      scheduleAutosave();
    };
    h.loadFailures = [this] { return projectHost.docSource.loadFailures; };
    return h;
  }

}  // namespace stencil::gui
