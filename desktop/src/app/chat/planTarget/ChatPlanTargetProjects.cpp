#include "ChatPlanTarget.hpp"
#include "SharedState.hpp"

#include "MainWindow.hpp"
#include "ChatSessionController.hpp"
#include "../../../support/modal/modalChrome.hpp"  // confirmModal — the browser-styled question
#include "RemoteSession.hpp"
#include "../../../canvas/CanvasWidget.hpp"
#include "../../../support/displayName.hpp"
#include "../../../support/notify/Notifications.hpp"
#include "SiblingWindows.hpp"
#include "PlanAwait.hpp"

#include <QAction>
#include <QApplication>
#include <QJsonObject>
#include <QPointer>
#include <QTimer>

namespace stencil::gui {
  // §10 openProject: the projects dialog's open path, unsaved-replace confirm included; answered
  // once the picture is in, so the plan's next action edits the opened project.
  void ChatPlanTarget::openProjectNamedThen(const QString& name, bool last, llm::OpDone done) {
    // "the last project I worked on" resolves HERE off updatedAt — the model never sees the list (session.js parity).
    const Project* pick = nullptr;
    QString note;
    if (last) {
      for (const auto& p : hooks.projectHost->projectList)
        if (!pick || p.meta.updatedAt > pick->meta.updatedAt) pick = &p;
      if (!pick) return done(true, QStringLiteral("there are no saved projects yet"));
    } else {
      pick = resolveLocalProject(name, &note);
    }
    if (!pick) return done(true, note);  // the note says why
    const QString id = QString::fromStdString(pick->meta.id);
    const QString nm = support::shortName(QString::fromStdString(pick->meta.name));
    const bool unsaved = hooks.canvas()->hasImage() && hooks.projectHost->activeProjectId.isEmpty() &&
                         hooks.remote->session->getLink().id.isEmpty();
    ConfirmSpec openSpec;
    openSpec.title = "Open project";
    openSpec.message = QString("Open \"%1\"? Any unsaved changes in the current window will be "
                               "replaced.")
                           .arg(nm);
    openSpec.confirmLabel = "Open";
    openSpec.confirmIcon = QStringLiteral("folder");
    if (unsaved && !confirmModal(&w, openSpec)) return done(true, QStringLiteral("open canceled"));
    const QString failed = QStringLiteral("could not open \"%1\"").arg(nm);
    PlanAwait::start(
        w, *hooks.popover, [done, failed](bool ok, const QString&) { done(true, ok ? QString() : failed); },
        [&](PlanAwait* await) {
          const QPointer<PlanAwait> guard(await);
          const auto landed = [guard](bool ok) {
            if (guard) guard->settle(ok, QString());
          };
          if (!hooks.projectHost->loadProjectIntoCanvas(id, true, landed)) landed(false);
        });
  }
  // §10 incognito: only togglable on a blank editor, like the action's own gate.
  bool ChatPlanTarget::setIncognito(bool on, QString* note) {
    if (!on && hooks.projectHost->incognito && hooks.canvas()->hasImage()) {
      // Leaving incognito with work on screen keeps it as a local project.
      const QString promoted = hooks.projectHost->promoteIncognitoToLocal();
      *note = QStringLiteral("left incognito — saved as the local project \"%1\"")
                  .arg(support::shortName(promoted));
      return true;
    }
    if (hooks.canvas()->hasImage()) {
      *note = QStringLiteral("incognito can only be turned ON from a blank editor");
      return true;
    }
    if (hooks.acts->incognito && hooks.acts->incognito->isChecked() != on)
      hooks.acts->incognito->setChecked(on);  // its toggled handler applies + notifies
    return true;
  }
  // §10 chatPanel: the panel's OWN placement calls (browser session.js setChatPlacement parity).
  bool ChatPlanTarget::setChatPlacement(int open, const QString& dock, QString* note) {
    if (const auto gate = hooks.console->cliGate(QStringLiteral("the assistant panel"))) {
      *note = *gate;
      return true;
    }
    if (!hooks.chatDock() || !hooks.acts->chat) {
      *note = QStringLiteral("there is no assistant panel here");
      return true;
    }
    // Show FIRST, then place: the placement paths animate a shown panel, and a hidden dock asked to float would stay docked.
    const bool show = open < 0 ? !dock.isEmpty() : open == 1;
    if (show && !hooks.acts->chat->isChecked()) hooks.acts->chat->setChecked(true);
    if (!dock.isEmpty()) {
      if (dock == QLatin1String("float")) {
        if (!hooks.chatDock()->isFloating()) hooks.chatDockHost->toggleChatFloat();
      } else {
        const Qt::DockWidgetArea area = dock == QLatin1String("left")    ? Qt::LeftDockWidgetArea
                                        : dock == QLatin1String("right")  ? Qt::RightDockWidgetArea
                                        : dock == QLatin1String("top")    ? Qt::TopDockWidgetArea
                                                                          : Qt::BottomDockWidgetArea;
        hooks.chatDockHost->dockChatTo(area);
      }
    }
    if (!show && hooks.acts->chat->isChecked()) hooks.acts->chat->setChecked(false);
    return true;
  }

  // §10 dialog: opened on the NEXT event-loop turn — they exec() modally, which would park the plan behind an unannounced window.
  bool ChatPlanTarget::openDialog(const QString& name, QString* note) {
    if (const auto gate = hooks.console->cliGate(QStringLiteral("a window"))) {
      *note = *gate;
      return true;
    }
    if (name.isEmpty()) {
      QWidget* open = QApplication::activeModalWidget();
      if (!open) {
        *note = QStringLiteral("no window is open");
        return true;
      }
      QTimer::singleShot(0, open, [open] { open->close(); });
      return true;
    }
    QAction* act = name == QLatin1String("projects")    ? hooks.acts->projects
                   : name == QLatin1String("servers")   ? hooks.acts->connect
                   : name == QLatin1String("shortcuts") ? hooks.acts->shortcuts
                   : name == QLatin1String("visuals")   ? hooks.acts->settings
                                                        : hooks.acts->info;
    if (!act || !act->isEnabled()) {
      *note = QStringLiteral("the %1 window is not available right now").arg(name);
      return true;
    }
    QTimer::singleShot(0, &w, [act] { act->trigger(); });
    return true;
  }

  // §10 clearProjects: LOCAL projects only, through the dialog's "Clear All (Local)" machinery.
  bool ChatPlanTarget::clearProjects(bool keepCurrent, QString* note) {
    // `keepCurrent` = "delete the others": without it the model clears the lot and loses the project outright.
    const QString keepId = keepCurrent ? hooks.projectHost->activeProjectId : QString();
    const bool keeping = !keepId.isEmpty();
    const int total = static_cast<int>(hooks.projectHost->projectList.size());
    QString keptName;
    int n = 0;
    for (const Project& p : hooks.projectHost->projectList) {
      if (keeping && QString::fromStdString(p.meta.id) == keepId) {
        keptName = support::shortName(QString::fromStdString(p.meta.name));
        continue;
      }
      ++n;
    }
    if (n == 0) {
      *note = total ? QStringLiteral("no other saved projects to clear")
                    : QStringLiteral("no saved projects to clear");
      return true;
    }
    ConfirmSpec spec;
    spec.title = keeping ? "Clear other projects" : "Clear all projects";
    spec.message = keeping
        ? QString("Are you sure? This removes the %1 other local project(s), keeping "
                  "\"%2\", and cannot be undone. Server projects are not affected.")
              .arg(n)
              .arg(keptName)
        : QString("Are you sure? This removes all %1 local project(s) and cannot be undone. "
                  "Server projects are not affected.")
              .arg(n);
    spec.confirmIcon = QStringLiteral("trash");
    spec.danger = true;
    if (!confirmModal(&w, spec)) {
      *note = QStringLiteral("clear canceled");
      return true;
    }
    const bool hadActive = !hooks.projectHost->activeProjectId.isEmpty();
    for (const Project& p : std::vector<Project>(hooks.projectHost->projectList))
      if (!keeping || QString::fromStdString(p.meta.id) != keepId) hooks.projectHost->flows.unshareLocal(QString::fromStdString(p.meta.id));
    if (keeping) {
      std::vector<Project> kept;
      for (const Project& p : hooks.projectHost->projectList)
        if (QString::fromStdString(p.meta.id) == keepId) kept.push_back(p);
      hooks.projectHost->projectList = std::move(kept);
    } else {
      hooks.projectHost->projectList.clear();
      if (hadActive) hooks.projectHost->flows.resetToBlankEditor();   // the open one went with them
    }
    SharedState::instance().saveProjects(&w);
    hooks.refreshActions();
    SiblingWindows::refreshDockMenu(hooks.projectHost->projectList);
    hooks.notify()->success(clearedToast(n));
    return true;
  }
  // §10 clearChat: only FLAG it — the confirm runs once the turn settles; a modal here would stall the plan.
  bool ChatPlanTarget::clearChat(QString*) {
    hooks.chatSession()->chatClearPending = true;
    return true;
  }
  // `image`: the turn's Nth attachment becomes the working image; an unsatisfiable index is reported back.
  bool ChatPlanTarget::loadAttachment(int index, QString* err) {
    if (index < 1 || index > hooks.chatSession()->chatTurnAttachments.size()) {
      if (err)
        *err = QStringLiteral("this message attached %1 image(s)")
                   .arg(hooks.chatSession()->chatTurnAttachments.size());
      return false;
    }
    hooks.loadImageWithLayout(hooks.chatSession()->chatTurnAttachments.at(index - 1), QJsonObject(), {}, {});
    hooks.chatSession()->chatActiveAttachment = index;   // it names an unnamed `save`
    hooks.refreshActions();
    hooks.onSelectionChanged();
    hooks.updateImageSizeInfo();
    return true;
  }
  // `save`: a LOCAL project, never a server publish; `dest` (echo-checked) redirects it.
  bool ChatPlanTarget::saveProject(const QString& name, const QString& dest,
                                   QString* err) {
    return hooks.chatAppliers->chatSaveProject(name, dest, err);
  }

  void ChatPlanTarget::saveProjectThen(const QString& name, const QString& dest, llm::OpDone done) {
    hooks.chatAppliers->chatSaveProjectThen(name, dest, std::move(done));
  }

  QString ChatPlanTarget::userTypedText() const {
    QStringList parts;
    for (const auto& m : hooks.chatSession()->chatHistory)
      if (m.role == QLatin1String("user") && m.typed && !m.peer) parts << m.text;
    return parts.join(QLatin1Char('\n'));
  }

  QImage ChatPlanTarget::renderResult() const { return hooks.canvas()->renderToImage(true); }
}  // namespace stencil::gui

