#pragma once
#include <QString>

#include <functional>
#include <memory>
#include <optional>

class QAction;
class QDialog;
class QWidget;

namespace stencil::llm {
  class PlanTarget;
}

namespace stencil::gui {

  class CanvasWidget;
  class Notifications;
  struct ContextMenuParts;
  struct Settings;
  struct WindowActions;
  struct ScriptRunResult;
  struct ScriptRunRules;

  // The .stc script's two hosts, the Data section's Script window and the context menu's flyout,
  // and a script file run from a drop or the OS: both run through the SAME PlanTarget.
  class ScriptHost {
   public:
    struct Hooks {
      QWidget* window = nullptr;   // the dialogs' and the flyout panel's parent
      WindowActions* acts = nullptr;
      ContextMenuParts* ctxMenu = nullptr;
      const Settings* settings = nullptr;
      std::function<CanvasWidget*()> canvas;
      std::function<Notifications*()> notify;
      std::function<bool*()> planRunning;   // the plan gate's flag; null once the window tears down
      std::function<std::shared_ptr<llm::PlanTarget>()> planTarget;
      std::function<int(QDialog&, QAction* opener)> execPopover;
      std::function<void()> reopenScriptFlyout;
      std::function<void()> refreshAfterEdit;   // the actions, the selection, the image size and the autosave
    };
    explicit ScriptHost(Hooks hooks) : hooks(std::move(hooks)) {}

    void openScript();
    // The QWidgetAction owns the panel, so the typed script survives the menu closing.
    void ensureScriptMenuPanel();
    void refreshAfterScript();
    void runScriptFromFile(const QString& path);

    /* A script a stencil:// link carried, once the picture it named has landed (`pictureBefore`
     * is the canvas original's cacheKey before that load; none = no picture was asked for): it
     * opens in the Script window, whatever `scriptMode` the link names — a link never runs it. */
    void adoptLinkedScript(const QString& text, std::optional<qint64> pictureBefore);

   private:
    void reportRun(const ScriptRunResult& result) const;
    static ScriptRunRules linkRules();
    // The run's hold on the plan gate, released when its last holder drops it; null (and said)
    // while a plan or another script holds the canvas.
    std::shared_ptr<void> holdPlanGate();

    Hooks hooks;
  };

}  // namespace stencil::gui
