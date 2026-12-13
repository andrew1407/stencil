// The points/lines panel and the "Selected Line:" bar wired to the canvas: row activation, hover
// cross-highlight both ways, the bar's line edits, and the panel's fold chevron.
#include "WindowAssembly.hpp"
#include "MainWindow.hpp"
#include "CanvasWidget.hpp"
#include "Notifications.hpp"
#include "SelectionPanel.hpp"
#include "SelectedLineBar.hpp"
#include "mainWindowShared.hpp"

#include <QAction>

namespace stencil::gui {

  void WindowAssembly::wirePanelSignals() {
    QObject::connect(w.selPanel, &SelectionPanel::pointActivated, &w,
                     [this](int i) { w.canvas->selectPoint(i); });
    QObject::connect(w.selPanel, &SelectionPanel::pointDeleteRequested, &w,
                     [this](int i) { w.canvas->deletePoint(i); });
    QObject::connect(w.selPanel, &SelectionPanel::pointCoordChanged, &w,
                     [this](int i, int axis, double v) { w.canvas->setPointCoord(i, axis, v); });

    // Hover cross-highlight, both directions (browser parity); never scrolls a list.
    QObject::connect(w.selPanel, &SelectionPanel::pointRowHovered, &w,
                     [this](int i) { w.canvas->setListHoverPoint(i); });
    QObject::connect(w.selPanel, &SelectionPanel::lineRowHovered, &w,
                     [this](int i) { w.canvas->setListHoverLine(i); });
    QObject::connect(w.canvas, &CanvasWidget::canvasHoverChanged, &w,
                     [this](int lineIdx, int ptIdx, int overLineIdx) {
                       const bool onPanelLine = ptIdx >= 0 && lineIdx == w.canvas->panelLineIdx();
                       w.selPanel->setCanvasHover(onPanelLine ? ptIdx : -1, overLineIdx);
                     });

    // "Selected Line:" bar → canvas mutators — drawingApp.js:181-195; no Delete here (browser parity).
    QObject::connect(w.selectedLineBar, &SelectedLineBar::lineColorChanged, &w,
                     [this](const QString& v, bool preview) { w.canvas->setSelectedLineColor(v, preview); });
    QObject::connect(w.selectedLineBar, &SelectedLineBar::linePointColorChanged, &w,
                     [this](const QString& v, bool preview) { w.canvas->setSelectedLinePointColor(v, preview); });
    QObject::connect(w.selectedLineBar, &SelectedLineBar::lineThicknessChanged, &w,
                     [this](int t) { w.canvas->setSelectedLineThickness(t); });
    QObject::connect(w.selectedLineBar, &SelectedLineBar::linePointSizeChanged, &w,
                     [this](int m) { w.canvas->setSelectedLinePointSize(m); });
    QObject::connect(w.selectedLineBar, &SelectedLineBar::lineStyleChanged, &w,
                     [this](const QString& s) { w.canvas->setSelectedLineStyle(s); });
    QObject::connect(w.selectedLineBar, &SelectedLineBar::lineFillChanged, &w,
                     [this](const QString& v, bool preview) { w.canvas->setSelectedLineFill(v, preview); });
    QObject::connect(w.selectedLineBar, &SelectedLineBar::unchainRequested, &w,
                     [this] { w.canvas->unchainSelectedLine(); });
    QObject::connect(w.selectedLineBar, &SelectedLineBar::deselectRequested, &w,
                     [this] { w.canvas->deselect(); });
    QObject::connect(w.canvas, &CanvasWidget::statusMessage, &w,
                     [this](const QString& text) { w.notify->success(text); });
    // Through acts.panel (View menu, Alt+X); folded under the canvas, the same chevron unfolds it.
    QObject::connect(w.selPanel, &SelectionPanel::collapseRequested, &w,
                     [this] { if (w.acts.panel) w.acts.panel->setChecked(w.narrow && w.narrow->panelFolded()); });
    w.selPanel->setToggleHint(w.keys.value("togglePointsList", "Alt+X"));   // shortcut in the chevron tooltip

    // Lines tab → index-keyed selection (Ctrl/⌘+Shift toggles multi-select) and removal.
    QObject::connect(w.selPanel, &SelectionPanel::lineListActivated, &w,
                     [this](int idx, bool multi) {
                       if (multi) w.canvas->toggleLineSelectionByIndex(idx);
                       else w.canvas->selectLineByIndex(idx);
                     });
    QObject::connect(w.selPanel, &SelectionPanel::lineListRemoveRequested, &w,
                     [this](int idx) { w.canvas->removeLineByIndex(idx); });
  }

}  // namespace stencil::gui
