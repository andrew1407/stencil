#pragma once
// The window's one enable/visibility pass over every action and control (browser drawingApp.updateButtons and
// control/state.js): the editing actions against the picture, its lines and a compare view, the empty state's
// buttons, the server and pairing gates and a viewer guest's lock.
#include <QString>
#include <functional>
#include <memory>
#include <utility>

class QComboBox;

namespace stencil::gui {

  class CanvasWidget;
  class ExportMenus;
  class PairController;
  class ProjectHost;
  class ProjectNameBar;
  class ProjectTitleController;
  class ThemePainter;
  class ToolbarBuilder;
  class UnitsController;
  struct ContextMenuParts;
  struct HotkeyTable;
  struct RemoteState;
  struct Settings;
  struct ToolbarControls;
  struct WindowActions;

  class ActionGate {
   public:
    struct Hooks {
      WindowActions* acts = nullptr;
      ToolbarControls* tools = nullptr;
      ProjectNameBar* nameBar = nullptr;
      UnitsController* units = nullptr;
      ContextMenuParts* ctxMenu = nullptr;
      HotkeyTable* keys = nullptr;
      Settings* settings = nullptr;
      RemoteState* remote = nullptr;
      ProjectHost* projectHost = nullptr;
      ThemePainter* theme = nullptr;
      ExportMenus* exportMenus = nullptr;
      ToolbarBuilder* toolbarBuilder = nullptr;
      std::unique_ptr<PairController>* pairing = nullptr;
      std::function<CanvasWidget*()> canvas;
      std::function<QComboBox*()> zoom;
      std::function<ProjectTitleController*()> projectTitle;
      std::function<QString()> viewerRefusal;   // pair §6b: '' while this editor takes edits
    };
    explicit ActionGate(Hooks hooks) : hooks(std::move(hooks)) {}

    void refresh();   // runs on every canvas change

   private:
    Hooks hooks;
  };

}  // namespace stencil::gui
