#pragma once
#include <QString>
#include <functional>
#include <utility>

class QAction;
class QRect;
class QScrollArea;
class QWidget;

namespace stencil::gui {

  class CanvasWidget;
  class ChatDock;
  class DataExportController;
  class MainWindow;
  class Notifications;
  class PairController;
  class ProjectHost;
  class ProjectTitleController;
  class StencilFileSync;
  struct HeldKeys;
  struct HotkeyTable;
  struct Settings;
  struct WindowActions;
  struct WindowOverlays;
  struct WindowParts;

  // Creates the window's QActions into its WindowActions, maps them to the hotkey table and
  // wires their handlers to the window. Runs once, from the constructor.
  class ActionsBuilder {
   public:
    struct Hooks {
      WindowActions* acts = nullptr;
      HeldKeys* held = nullptr;
      HotkeyTable* keys = nullptr;
      WindowOverlays* overlays = nullptr;
      WindowParts* parts = nullptr;
      ProjectHost* projectHost = nullptr;
      Settings* settings = nullptr;
      std::function<CanvasWidget*()> canvas;
      std::function<ChatDock*()> chatDock;
      std::function<Notifications*()> notify;
      std::function<QScrollArea*()> scroll;
      std::function<DataExportController*()> dataExport;
      std::function<PairController*()> pairing;
      std::function<ProjectTitleController*()> projectTitle;
      std::function<StencilFileSync*()> stencilSync;
      std::function<void(const QString& mode, bool asUndoStep)> applyImageFilter;
      std::function<QWidget*(QAction*)> buttonForAction;
      std::function<void(QWidget* anchor)> openChatCompact;
      std::function<void()> openCropDialog;
      std::function<void()> openPairDialog;
      std::function<void()> persistSettings;
      std::function<void()> refreshActions;
      std::function<void()> saveSessionNow;
      std::function<void(QAction*, const QString&)> setActionTip;
      std::function<void(bool show, bool animate)> setPanelShown;
    };
    ActionsBuilder(MainWindow& w, Hooks hooks) : w(w), hooks(std::move(hooks)) {}

    QAction* newAction(const QString& text, const QString& seq);
    // Phases in call order — menus and toolbar iterate the actions in CREATION order; never reorder.
    void buildActions();
    void createCoreActions();   // the three below, in menu order
    void createImageActions();
    void createEditViewActions();
    void createProjectActions();
    void createDataActions();
    void createFullscreenWindowAction();
    void createCloseWindowAction();
    void createPairActions();
    void wireActionHandlers();
    // Its three runs, in order: the picture's own actions, the drawing and view ones, the windows'.
    void wireImageActions();
    void wireEditActions();
    void wireZoomKeys();
    void wireWindowActions();
    void mapHotkeyActions();
    void setActionTooltips();

    void bindRevealAnchors();
    void bindRevealAnchor(QAction* a);

   private:
    MainWindow& w;
    Hooks hooks;
  };

  // Clear All Lines asked, then done as one undo step (browser drawingApp.js clearAllLines); the confirm
  // grows out of `from` (GLOBAL), an invalid rect = the gesture that raised it.
  void askClearAllLines(QWidget* parent, CanvasWidget* canvas, Notifications* notify, const QRect& from);

}  // namespace stencil::gui
