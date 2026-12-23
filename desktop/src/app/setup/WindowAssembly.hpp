#pragma once

class QWidget;

namespace stencil::gui {

  class MainWindow;
  struct Settings;

  // The constructor's phases: the canvas area and its filters, the docks, the chat dock and its
  // session, the overlays, the page and zoom controls, the sync controllers, the signal wiring
  // and the persisted state, then the narrow-window steps. It connects and routes to the window
  // and its parts, nothing more.
  class WindowAssembly {
   public:
    explicit WindowAssembly(MainWindow& w) : w(w) {}

    void setupCanvasArea();
    void setupDropHint(QWidget* central);
    void holdPictureUnderReveals();
    void installWindowFilters();
    void setupDocks();
    void setupChatDock();
    void makeChatSession();   // setupChatDock's controller, then its placement signals
    void wireChatDockPlacement();
    void installPanelShimmers();
    void setupOverlaysAndStatus();
    void setupPageAndZoomControls();
    void setupSyncControllers();
    void setupChatShare();   // WindowAssemblyChatShare.cpp
    void setupChatPictures();
    void setupChatFullscreen();
    void wireSignals();
    void wireCanvasSignals();
    void wirePanelSignals();
    void wireLineRows();
    void restorePersistedState(bool restoreLast);
    void followShared(const Settings& s);
    void setupNarrowLayout();

   private:
    MainWindow& w;
  };

}  // namespace stencil::gui
