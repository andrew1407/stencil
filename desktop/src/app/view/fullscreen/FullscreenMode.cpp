// Fullscreen's toggle in its two kinds (the screen, or the window it is in): what it hides and gives back, the
// canvas filling the window and the bars' marks. The reveal is FullscreenModeReveal.cpp, the zoom FullscreenModeZoom.cpp.
#include "FullscreenMode.hpp"
#include "../../../support/skin/skinMetrics.hpp"
#include "../../../support/theme/faceSwap.hpp"
#include "../../chrome/BoxGlide.hpp"
#include "../../chrome/PanelSlide.hpp"
#include "toolbarMetrics.hpp"
#include "ToolbarControls.hpp"
#include "WindowActions.hpp"
#include "PaintedTheme.hpp"
#include "iconSet.hpp"
#include "SelectionPanel.hpp"
#include "../../../support/control/reveal/controlReveal.hpp"
#include "imageAnchor.hpp"   // TOOLBAR_FOLDING_PROPERTY
#include "ChatFullscreen.hpp"

#include <QAction>
#include <QLayout>
#include <QMainWindow>
#include <QMenuBar>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QTimer>
#include <QToolBar>
#include <utility>

namespace stencil::gui {

  void FullscreenMode::toggleFullscreen() {
    if (!state.active) state.inWindow = false;
    flipFullscreen();
  }

  void FullscreenMode::flipFullscreen() {
    QMainWindow& w = *hooks.window;
    QScrollArea* scroll = hooks.scroll();
    SelectionPanel* selPanel = hooks.selPanel();
    ToolbarControls& tools = *hooks.tools;
    WindowActions& acts = *hooks.acts;
    // Whatever is in the air goes first: the switch hides every toolbar, and a cloud would be left over the bare canvas.
    stopDustClouds(&w);
    // In the window the view's box glides to its new room; the screen kind has the system's own flight.
    const bool glide = state.inWindow && scroll && w.isVisible();
    const QRect glideFrom = glide ? QRect(scroll->mapTo(&w, QPoint(0, 0)), scroll->size()) : QRect();
    if (state.active) {
      state.active = false;
      syncFullscreenGlyph();
      markFullscreenBars(false);
      state.bars.clear();
      // A leftover slide / fixed height would fight the restore below.
      hooks.stopBarsSlide();
      hooks.releaseBarsVeils();   // a pour cut short leaves its ground-coloured covers over the rows
      for (QToolBar* b : w.findChildren<QToolBar*>()) {
        b->setMinimumHeight(0);
        b->setMaximumHeight(QWIDGETSIZE_MAX);
        b->setProperty(TOOLBAR_FOLDING_PROPERTY, false);
      }
      state.barsShown = state.panelShown = false;
      fitCanvasToWindow(false);
      beginFullscreenZoom();
      if (w.menuBar()) w.menuBar()->setVisible(true);
      if (tools.canvasFoot) tools.canvasFoot->setVisible(true);  // the read-out and the hint (browser .canvas-foot)
      // The size readout's DOCK too: its height is pinned, so hiding only the bar left an empty band.
      if (tools.imageInfoHost) tools.imageInfoHost->setVisible(true);
      if (tools.imageInfoDock) tools.imageInfoDock->setVisible(true);
      // The header row ALWAYS returns — it is the only way to re-show the tool rows.
      if (tools.headerToolbar) { tools.headerToolbar->setMaximumHeight(QWIDGETSIZE_MAX); tools.headerToolbar->setVisible(true); }
      hooks.setToolbarsShown(state.wasToolbars, false);
      // Sync the checks WITHOUT re-firing the animated toggled handlers.
      if (acts.toolbars) { QSignalBlocker b(acts.toolbars); acts.toolbars->setChecked(state.wasToolbars); }
      if (acts.panel) { QSignalBlocker b(acts.panel); acts.panel->setChecked(state.wasPanel); }
      hooks.setPanelShown(state.wasPanel, false);
      hooks.positionOverlayArrows();
      // Last: macOS paints the window synchronously inside showNormal() for its exit snapshot, and keeps that frame (user report).
      if (!std::exchange(state.inWindow, false)) askScreen(false);
    } else {
      // Enter: hide the top menu and the points panel; a cursor poll re-reveals each from its edge (browser parity).
      state.wasToolbars = acts.toolbars ? acts.toolbars->isChecked() : true;
      state.wasPanel = acts.panel ? acts.panel->isChecked() : true;   // was the panel expanded (vs rail)?
      // Capture the real width BEFORE hiding, or the edge reveal slides to setPanelShown's 320px default and snaps back.
      if (!hooks.panelSlide->anim && selPanel->isVisible() && selPanel->width() > 120) hooks.panelSlide->restoreWidth = selPanel->width();
      hooks.setToolbarsVisible(false);
      if (w.menuBar()) w.menuBar()->setVisible(false);
      if (tools.canvasFoot) tools.canvasFoot->setVisible(false);  // the read-out and the hint, so the canvas fills the screen
      // The image-size readout belongs to the tool rows; it returns with them (refreshStatusHintVisibility).
      if (tools.imageInfoHost) tools.imageInfoHost->setVisible(false);
      if (tools.imageInfoDock) tools.imageInfoDock->setVisible(false);   // …its pinned band with it
      selPanel->setVisible(false);   // hidden in fullscreen; revealed on right-edge hover
      state.barsShown = state.panelShown = false;
      state.active = true;
      syncFullscreenGlyph();
      markFullscreenBars(true);
      fitCanvasToWindow(true);
      beginFullscreenZoom();
      if (!state.inWindow) askScreen(true);
      w.setFocus(Qt::OtherFocusReason);   // help key events reach us for the Escape-exits path
      // The TOOL rows only — the header row stays away for the whole session, as the browser's fullscreen does.
      state.bars.clear();
      for (QToolBar* b : w.findChildren<QToolBar*>())
        if (b != tools.headerToolbar) state.bars.append(b);
      // One pass where the pointer already rests (the Fullscreen button sits in the top band).
      QTimer::singleShot(16, &w, [this] { fsHoverTick(); });
    }
    if (state.active || glide) hooks.refreshNarrow();   // fullscreen is wide; leaving the screen, the resize re-reads it
    if (state.chat) state.chat->sync();   // its lock shows, and an unpinned chat goes or comes back
    // Guarded so it never re-enters through a toggled slot.
    if (acts.fullscreen) { QSignalBlocker b(acts.fullscreen); acts.fullscreen->setChecked(state.active); }
    syncFullscreenTip();
    if (!glide) return;
    hooks.settleFoldLayout();   // photographed as it now stands
    BoxGlide::play(&w, scroll, glideFrom, [this] { return state.zoomAnim != nullptr; });
  }

  void FullscreenMode::toggleFullscreenKind(bool inWindow) {
    if (!state.active || state.inWindow == inWindow) {
      if (!state.active) state.inWindow = inWindow;
      flipFullscreen();
      return;
    }
    // A switch: the rows stay hidden, only the window's own state moves, and the zoom rides across it.
    state.inWindow = inWindow;
    beginFullscreenZoom();
    askScreen(!inWindow);
    syncFullscreenTip();
  }

  // Each ask the window passes on to the platform awaits its echo, which may land after the next ask.
  void FullscreenMode::askScreen(bool on) {
    QMainWindow& w = *hooks.window;
    const bool was = (w.windowState() & Qt::WindowFullScreen) != 0;
    if (on) w.showFullScreen(); else w.showNormal();
    if (((w.windowState() & Qt::WindowFullScreen) != 0) != was) state.noteAsk(on);
  }

  // Left in the mode's state by a system exit, a normal window kept its rows hidden. Only a real crossing counts:
  // our own switch already moved fs.active, so it reads as no change.
  void FullscreenMode::followSystemFullscreen(Qt::WindowStates was, Qt::WindowStates now) {
    const bool on = (now & Qt::WindowFullScreen) != 0;
    if (((was & Qt::WindowFullScreen) != 0) != on && on != onScreen()) followScreen(on);
  }

  // An ask's echo is never the system's switch, though the entry's may land after a quick exit.
  void FullscreenMode::followPlatformState(Qt::WindowStates now) {
    const bool on = (now & Qt::WindowFullScreen) != 0;
    if (!state.takeEcho(on)) { followScreen(on); return; }
    if (on == onScreen()) return;
    // The platform stands where the mode does not: a later ask it dropped mid-transition, or one a stale echo made a
    // no-op, never went out. Asked again once the turn's echoes are in; one still on its way is only repeated.
    QTimer::singleShot(0, hooks.window, [this] {
      if (((hooks.window->windowState() & Qt::WindowFullScreen) != 0) != onScreen()) askScreen(onScreen());
    });
  }

  // Judged when it runs, so a second word on the same switch changes nothing.
  void FullscreenMode::followScreen(bool on) {
    QTimer::singleShot(0, hooks.window, [this, on] {
      if (on == onScreen()) return;
      // The system took the screen from the in-window kind: adopt it rather than leave.
      if (on && state.active) {
        state.inWindow = false;
        syncFullscreenTip();
        return;
      }
      toggleFullscreen();
    });
  }

  // Pins the dock's own height too, or QMainWindow draws a drag grip above the canvas. Brackets OUT to enter, IN to leave (browser fullscreen/layer.js).
  void FullscreenMode::syncFullscreenGlyph() {
    WindowActions& acts = *hooks.acts;
    if (!acts.fullscreen) return;
    const QString name = state.active ? QStringLiteral("minimize") : QStringLiteral("maximize");
    hooks.painted->iconNames.insert(acts.fullscreen, name);
    const QColor ink = hooks.toolIconColor(acts.fullscreen);
    acts.fullscreen->setIcon(themedIcon(name, ink, TOOL_ICON));
  }

  // Fullscreen's canvas fills the window edge to edge, as the browser's (fullscreen.css inset: 0): the window's
  // gutters showed its own ground round it, and a pointer flung into the right one missed the panel's band.
  void FullscreenMode::fitCanvasToWindow(bool fill) {
    QLayout* centralLayout = hooks.centralLayout();
    SelectionPanel* selPanel = hooks.selPanel();
    if (!centralLayout) return;
    centralLayout->setContentsMargins(0, 0, fill ? 0 : CENTRAL_SIDE_MARGIN, fill ? 0 : support::canvasFootGap());
    if (QLayoutItem* row = centralLayout->count() ? centralLayout->itemAt(0) : nullptr)
      if (QLayout* l = row->layout()) l->setContentsMargins(fill ? 0 : 6, 0, 0, 0);
    if (selPanel) selPanel->setContentsMargins(0, 0, fill ? 0 : hooks.panelSlide->EDGE_GAP, 0);   // the list meets the edge
    if (!fill) hooks.updatePanelReopenButton();   // the right inset follows the chevron again
  }

  // Qt matches property selectors at polish time, so the flag needs a re-polish.
  void FullscreenMode::markFullscreenBars(bool on) {
    QMainWindow& w = *hooks.window;
    QScrollArea* scroll = hooks.scroll();
    SelectionPanel* selPanel = hooks.selPanel();
    if (selPanel) selPanel->setCollapseChevronVisible(!on);
    // The host, and the panel's own named surfaces under it, which match through its flag.
    const auto mark = [on](QWidget* host, const char* name) {
      if (!host) return;
      host->setProperty(name, on);
      QList<QWidget*> restyle{host};
      for (QWidget* x : host->findChildren<QWidget*>(QRegularExpression(QStringLiteral("^selPanel")))) restyle << x;
      for (QWidget* x : restyle) gui::repolish(x);
    };
    for (QToolBar* b : w.findChildren<QToolBar*>()) if (b != hooks.tools->headerToolbar) mark(b, "fsBar");
    // The canvas loses its frame [fsView]; the panel's separator takes the canvas ground [fsEditor]; the panel fills its height [fsPanel].
    mark(scroll, "fsView");
    if (scroll) gui::repolish(scroll, /*styleChange=*/true);   // QFrame re-reads its cached frame width
    mark(hooks.editor(), "fsEditor"); mark(selPanel, "fsPanel");
    w.setProperty("fsWindow", on); gui::repolish(&w, /*styleChange=*/true);   // no page gap beside a docked chat (shell.qss)
  }

}  // namespace stencil::gui
