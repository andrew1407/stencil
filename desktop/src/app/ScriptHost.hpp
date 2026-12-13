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
      std::function<quint64()> loadFailures;    // DocumentSource::loadFailures
    };
    // Where the window stood before a linked picture's load: the canvas original's cacheKey and the
    // failed-load count, so the wait ends when either moves.
    struct LinkedPictureWait {
      qint64 pictureBefore = 0;
      quint64 failuresBefore = 0;
    };
    explicit ScriptHost(Hooks hooks) : hooks(std::move(hooks)) {}

    void openScript();
    // The QWidgetAction owns the panel, so the typed script survives the menu closing.
    void ensureScriptMenuPanel();
    void refreshAfterScript();
    void runScriptFromFile(const QString& path);

    /* A script a stencil:// link carried, once the picture it named has landed or failed (none = no
     * picture was asked for) and no other window's question is up: it opens in the Script window,
     * whatever `scriptMode` the link names — a link never runs it. */
    void adoptLinkedScript(const QString& text, std::optional<LinkedPictureWait> wait);
    // The run's hold on the plan gate, released when its last holder drops it; null (and said)
    // while a plan or another script holds the canvas.
    std::shared_ptr<void> holdPlanGate();

   private:
    void reportRun(const ScriptRunResult& result) const;
    static ScriptRunRules linkRules();

    Hooks hooks;
  };

}  // namespace stencil::gui
