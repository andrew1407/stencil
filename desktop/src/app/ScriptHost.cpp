#include "ScriptHost.hpp"
#include "ContextMenuParts.hpp"
#include "WindowActions.hpp"
#include "fileStore.hpp"
#include "planExecutor.hpp"
#include "ScriptDialog.hpp"
#include "popupGuards.hpp"
#include "ScriptMenuPanel.hpp"
#include "Notifications.hpp"
#include "scriptFile.hpp"
#include "scriptRun.hpp"
#include "ScriptBuffer.hpp"
#include "theme.hpp"

#include <QFileDialog>
#include <QFileInfo>
#include <QTimer>
#include <QPointer>
#include <QWidgetAction>

#include <memory>

// The Data section's script window and the context menu's script flyout. Neither edits the
// project itself: both run through the SAME PlanTarget the assistant's op plans drive.
// Browser twins: js/ui/script/modal.js and js/ui/ctx/script.js.
namespace stencil::gui {

  // A run's verdict, said the same way wherever it was started from.
  void ScriptHost::reportRun(const ScriptRunResult& result) const {
    Notifications* notify = hooks.notify();
    if (!notify) return;
    if (result.isOk) {
      notify->success(QObject::tr("Script executed successfully"));
      return;
    }
    notify->error(result.line > 0 ? QObject::tr("Script failed at line %1 — %2")
                                          .arg(result.line)
                                          .arg(result.error)
                                    : result.error);
  }

  // Rule 9: the script a link delivered, until the user changes it, opens web images only.
  ScriptRunRules ScriptHost::linkRules() {
    return ScriptRunRules{model::ScriptBuffer::instance().isFromLink()};
  }

  // A script suspends across its loads, so it holds the gate a plan holds: no chat turn, reload
  // or second run lands between its ops and its undo checkpoints.
  std::shared_ptr<void> ScriptHost::holdPlanGate() {
    bool& running = *hooks.planRunning();
    if (running) {
      if (Notifications* notify = hooks.notify()) notify->info(QObject::tr("Wait for the running plan or script to finish"));
      return nullptr;
    }
    running = true;
    // Non-null so the caller can test it; the deleter only lets go of the gate, deleting nothing.
    return std::shared_ptr<void>(static_cast<void*>(hooks.window),
                                 [self = QPointer<QWidget>(hooks.window), flag = hooks.planRunning](void*) {
                                   if (!self) return;
                                   if (bool* gate = flag()) *gate = false;
                                 });
  }

  void ScriptHost::openScript() {
    ScriptDialog dlg(QString(), hooks.window);

    // Run applies the script UNDER the window and leaves it open: closing and re-exec'ing
    // read as the window flickering away, and a failure's diagnostics belong in front of you.
    QObject::connect(&dlg, &ScriptDialog::runRequested, &dlg, [this, &dlg] {
      auto gate = holdPlanGate();
      if (!gate) return;
      const auto target = hooks.planTarget();
      // The dialog's own parse — the one it coloured from — so a Run lexes the text once.
      runScriptThen(dlg.program(), *target,
                    [this, target, gate, shown = QPointer<ScriptDialog>(&dlg)](const ScriptRunResult& result) {
                      reportRun(result);
                      if (!result.isOk && shown) shown->showRunDiagnostics();
                      if (result.isOk || result.ops > 0) refreshAfterScript();   // part-ran still stands
                    },
                    linkRules());
    });
    hooks.execPopover(dlg, hooks.acts->script);
  }

  // The QWidgetAction owns the panel, so the per-right-click menu rebuild can re-add it and
  // the typed script outlives the menu.
  void ScriptHost::ensureScriptMenuPanel() {
    if (hooks.ctxMenu->scriptAction) return;
    ScriptMenuPanel::Hooks panelHooks;
    // In place: the menu stays open, with the strip and the underlines on the text that ran.
    panelHooks.run = [this](QString text) {
      auto gate = holdPlanGate();
      if (!gate) return;
      const auto target = hooks.planTarget();
      runScriptThen(model::ScriptDoc::parse(text), *target,
                    [this, target, gate](const ScriptRunResult& result) {
                      reportRun(result);
                      if (result.ops > 0) refreshAfterScript();
                    },
                    linkRules());
    };
    // Qt closes every popup the moment a file dialog opens, native or not, so the chain is
    // dismissed deliberately and PUT BACK afterwards: the flyout is where it was, either way.
    panelHooks.upload = [this] {
      closeOpenPopupMenus();
      QTimer::singleShot(0, hooks.window, [this] {
        const QString path =
            QFileDialog::getOpenFileName(hooks.window, QObject::tr("Open script"), QString(), scriptFileFilter());
        QString text;
        if (path.isEmpty()) {
          hooks.reopenScriptFlyout();
        } else if (!readScriptFile(path, &text)) {
          if (hooks.notify()) hooks.notify()->error(QObject::tr("Could not read %1").arg(QFileInfo(path).fileName()));
          hooks.reopenScriptFlyout();
        } else {
          asScriptMenu(hooks.ctxMenu->scriptPanel)->setScript(text);
          if (hooks.notify())
            hooks.notify()->info(QObject::tr("Loaded %1 into the script flyout").arg(QFileInfo(path).fileName()));
          hooks.reopenScriptFlyout();
        }
      });
    };
    panelHooks.download = [this] {
      const QString text = asScriptMenu(hooks.ctxMenu->scriptPanel)->script();
      closeOpenPopupMenus();
      QTimer::singleShot(0, hooks.window, [this, text] {
        const QString path = QFileDialog::getSaveFileName(hooks.window, QObject::tr("Save script"),
                                                          QStringLiteral("stencil.stc"),
                                                          scriptFileFilter());
        if (!path.isEmpty() && !writeScriptFile(path, text) && hooks.notify())
          hooks.notify()->error(QObject::tr("Could not write %1").arg(QFileInfo(path).fileName()));
        hooks.reopenScriptFlyout();
      });
    };
    panelHooks.notice = [this](QString text) { if (Notifications* n = hooks.notify()) n->success(text); };

    auto* panel = new ScriptMenuPanel(hooks.window, std::move(panelHooks));
    hooks.ctxMenu->scriptPanel = panel;
    hooks.ctxMenu->scriptEditor = panel->editor();
    hooks.ctxMenu->scriptAction = new QWidgetAction(hooks.window);
    hooks.ctxMenu->scriptAction->setDefaultWidget(panel);   // takes ownership of the panel
    panel->restyle(themePalette(resolveDark(hooks.settings->themeMode), hooks.settings->accentColor));
  }

  // A script edits the same state the toolbar does, so the same refresh follows it.
  void ScriptHost::refreshAfterScript() {
    hooks.refreshAfterEdit();
  }

  // Used by a dropped .stc and by an .stc opened from the OS: run it straight away.
  void ScriptHost::runScriptFromFile(const QString& path) {
    auto gate = holdPlanGate();
    if (!gate) return;
    const auto target = hooks.planTarget();
    runScriptFileThen(path, *target, [this, target, gate](const ScriptRunResult& result) {
      reportRun(result);
      if (result.ops > 0) refreshAfterScript();
    });
  }

}  // namespace stencil::gui
