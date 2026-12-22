#pragma once
#include "FullscreenController.hpp"

#include <functional>
#include <QList>
#include <QPointer>
#include <QString>
#include <Qt>

class QAction;
class QColor;
class QLayout;
class QMainWindow;
class QMenu;
class QScrollArea;
class QToolBar;
class QToolButton;
class QWidget;

namespace stencil::gui {

  class CanvasWidget;
  class SelectionPanel;
  struct PaintedTheme;
  struct PanelSlide;
  struct ToolbarControls;
  struct WindowActions;

  // Fullscreen in its two kinds (the screen, or the window it is in): the toggle, the edge-hover reveal of the
  // bars it hid, the zoom hand-off, and the toggle button's gestures and menu (browser ui/fullscreen/).
  class FullscreenMode {
   public:
    struct Hooks {
      QMainWindow* window = nullptr;
      WindowActions* acts = nullptr;
      ToolbarControls* tools = nullptr;
      PanelSlide* panelSlide = nullptr;
      PaintedTheme* painted = nullptr;
      std::function<QScrollArea*()> scroll;
      std::function<SelectionPanel*()> selPanel;
      std::function<CanvasWidget*()> canvas;
      std::function<QWidget*()> editor;
      std::function<QLayout*()> centralLayout;
      std::function<bool()> edgeReveal;   // Visuals' edge reveals on
      std::function<void(bool show, bool animate)> setPanelShown;
      std::function<void(bool show, bool animate)> setToolbarsShown;
      std::function<void(bool on)> setToolbarsVisible;
      std::function<void(const QList<QToolBar*>& bars, bool show)> slideBars;
      std::function<void()> stopBarsSlide;
      std::function<void()> releaseBarsVeils;
      std::function<void()> settleFoldLayout;
      std::function<void()> updatePanelReopenButton;
      std::function<void()> positionOverlayArrows;
      std::function<void()> refreshNarrow;
      std::function<void(double scale)> setZoom;
      std::function<QColor(QAction*)> toolIconColor;
      std::function<void(QAction*, const QString&)> setActionTip;
    };
    explicit FullscreenMode(Hooks hooks) : hooks(std::move(hooks)) {}

    FullscreenController state;

    // On: off. Off: the screen kind.
    void toggleFullscreen();
    // Into `inWindow`'s kind, out when it is the live one, a switch from the other (browser layer.js choose).
    void toggleFullscreenKind(bool inWindow);
    void syncFullscreenTip();
    void wireFullscreenButton();
    void fullscreenButtonClick(bool inWindow);
    void popupFullscreenMenu(QToolButton* btn, bool held);   // held: the press's release picks or closes
    // The Full Screen and Fullscreen in Window rows; the live kind's row is its exit.
    void addFullscreenKindRows(QMenu& menu, int iconPx);
    // A window-state change the app's code made outside the toggle (its own event, not the platform's).
    void followSystemFullscreen(Qt::WindowStates was, Qt::WindowStates now);
    // The platform's late word on a window-state change: an echo of the app's own ask, or the system's switch
    // (the green button, ctrl-cmd-F, the Window menu), which skips toggleFullscreen.
    void followPlatformState(Qt::WindowStates now);
    void fsHoverTick();
    // FLIP out of / into the viewport box (js/ui/motion.js); the chosen zoom is preserved.
    void beginFullscreenZoom();
    void startFullscreenZoom();

    QPointer<QMenu> fsMenu;   // the fullscreen toggle's menu of both kinds, built on first use

   private:
    void syncFullscreenGlyph();
    void flipFullscreen();   // the live kind, on or off
    void askScreen(bool on);
    void followScreen(bool on);
    bool onScreen() const { return state.active && !state.inWindow; }
    void markFullscreenBars(bool on);
    void fitCanvasToWindow(bool fill);
    Hooks hooks;
  };

}  // namespace stencil::gui
