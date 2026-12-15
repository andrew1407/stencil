#pragma once
// The header row's project-name group (NameGroupBuilder.cpp): the name field, its ✎ / 🎨 / copy chips, the
// inline rename's ✓ / ✗ and the "?" status hint beside it. Owned by ToolbarBuilder.
// Browser twin: browser/js/ui/toolbar/topbar.js.
#include <functional>
#include <utility>

class QHBoxLayout;
class QToolBar;
class QToolButton;

namespace stencil::gui {

  class MainWindow;
  class ProjectHost;
  class ProjectNameBar;
  class ProjectTitleController;
  struct ToolbarControls;
  struct WindowActions;

  class NameGroupBuilder {
   public:
    struct Hooks {
      WindowActions* acts = nullptr;
      ProjectNameBar* nameBar = nullptr;
      ProjectHost* projectHost = nullptr;
      ToolbarControls* tools = nullptr;
      std::function<ProjectTitleController*()> projectTitle;
    };
    NameGroupBuilder(MainWindow& w, Hooks hooks) : w(w), hooks(std::move(hooks)) {}

    void buildProjectNameGroup(QToolBar* bar);
    // The "?" comes or goes by its slot's width, the name beside it sliding (browser toolbar.js slideHint).
    void slideStatusHint(bool show);

   private:
    // The name group's ✓/✗ (hidden until edit mode) and the field's edit wiring.
    void buildNameEditChips(QHBoxLayout* nameLay);
    void wireNameField();
    void buildNameCopyChip(QHBoxLayout* nameLay, const std::function<void(QToolButton*)>& sizeToRow);

    MainWindow& w;
    Hooks hooks;
  };

}  // namespace stencil::gui
