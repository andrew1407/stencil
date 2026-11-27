// The Projects window's stay-open requests: the dialog confirms in place, the window acts and
// repaints it — clear all, remove, rename, expiry, "Open in", the copy menu.
#include "SharedState.hpp"
#include "PairController.hpp"
#include "PairTarget.hpp"
#include "SiblingWindows.hpp"
#include "MainWindow.hpp"
#include "displayName.hpp"
#include "Notifications.hpp"
#include "ProjectsDialog.hpp"
#include "CanvasWidget.hpp"
#include "../../../support/control/reveal/modeGhost.hpp"
#include "RemoteSession.hpp"
#include "../../../support/motion/DisintegrateOverlay.hpp"

namespace stencil::gui {

  namespace {
    // How long a rebuild waits for the removal wipe (ProjectsDialog::retireRow's own gate).
    // …or for the rows' own slide or shrink under Sliding / Transition (browser: settle after the leave).
    int rebuildAfterWipeMs() {
      if (support::isDustAllowed()) return support::motionMs(DisintegrateOverlay::DUST_MS);
      if (modeGhostMotion()) return support::motionMs(MODE_ROW_MS) + MODE_ROW_SETTLE_MS;
      return 0;
    }
  }  // namespace

  // Clear all and Remove, handled WHILE the dialog is up: it confirms itself, we remove, it repaints.
  void ProjectFlows::wireProjectsRemoval(ProjectsDialog& dlg, const std::function<bool()>& unsavedSession) {
    QObject::connect(&dlg, &ProjectsDialog::clearAllRequested, w.window, [this, &dlg, unsavedSession] {
      const int n = static_cast<int>(host.projectList.size());
      const bool hadActive = !host.activeProjectId.isEmpty();
      for (const Project& p : std::vector<Project>(host.projectList)) unshareLocal(QString::fromStdString(p.meta.id));
      host.projectList.clear();
      if (hadActive) resetToBlankEditor();   // the open one went with them
      SharedState::instance().saveProjects(w.window);
      w.refreshActions();
      SiblingWindows::refreshDockMenu(host.projectList);
      // Rows are still scattering; rebuild once the motes have landed (browser: beginRemoval).
      QPointer<ProjectsDialog> live(&dlg);
      QTimer::singleShot(rebuildAfterWipeMs(), w.window, [this, live, unsavedSession] {
        if (live) live->setProjects(host.projectList, unsavedSession(), host.incognito);
      });
      if (n) w.notify->success(clearedToast(n));
    });
    // Same stay-open pattern: remove, then repaint once the dust lands.
    QObject::connect(&dlg, &ProjectsDialog::removeRequested, w.window,
                     [this, &dlg, unsavedSession](const QVector<QPair<QString, QString>>& items) {
      QPointer<ProjectsDialog> live(&dlg);
      const bool single = items.size() == 1 && items.first().second.isEmpty();
      // A project open in another window cannot be removed (browser "open in another tab" guard).
      if (single && host.projectOpenInOtherWindow(items.first().first)) {
        w.notify->error("That project is open in another window — close it there first");
        if (live) live->setProjects(host.projectList);
        return;
      }
      // A server row leaves the open list at once, a refused delete relists it (user report).
      for (const auto& pr : items) {
        if (pr.second.isEmpty()) {
          eraseLocalProject(pr.first);
        } else if (auto* c = w.remote.conns() ? w.remote.conns()->find(pr.second) : nullptr) {
          c->deleteProjectAsync(pr.first, [live](bool ok) { if (!ok && live) live->relistServers(); });
        }
      }
      if (live) live->dropServerRows(items);
      SharedState::instance().saveProjects(w.window);
      w.refreshActions();
      SiblingWindows::refreshDockMenu(host.projectList);  // drop it from the Dock "recent" list
      w.notify->success(clearedToast(static_cast<int>(items.size())));
      QTimer::singleShot(rebuildAfterWipeMs(), w.window, [this, live, unsavedSession] {
        if (live) live->setProjects(host.projectList, unsavedSession(), host.incognito);
      });
    });
  }

  void ProjectFlows::wireProjectsRequests(ProjectsDialog& dlg,
                                          const std::function<bool()>& unsavedSession) {
    wireProjectsRemoval(dlg, unsavedSession);
    // A paired guest's rows offer its host (contracts/pair §6a), for as long as it is one: a pairing
    // that ends or begins under the open list gives each row its own place back.
    dlg.setPair(pairTarget::projectsPair(w.pairing.get()));
    if (w.pairing)
      QObject::connect(w.pairing.get(), &PairController::changed, &dlg, [this, &dlg, unsavedSession] {
        if (dlg.setPair(pairTarget::projectsPair(w.pairing.get())))
          dlg.setProjects(host.projectList, unsavedSession(), host.incognito);
      });
    // Inline rename: same stay-open pattern.
    QObject::connect(&dlg, &ProjectsDialog::renameRequested, w.window,
                     [this, &dlg](const QString& id, const QString& name) {
      renameProjectById(id, name);
      dlg.setProjects(host.projectList);
    });
    // A server row repaints from its own cached record once the PUT lands; a local one now.
    QObject::connect(&dlg, &ProjectsDialog::descriptionRequested, w.window,
                     [this, &dlg](const QString& id, const QString& server, const QString& text) {
      QPointer<ProjectsDialog> live(&dlg);
      setProjectDescriptionById(id, server, text, [live, id, server, text](bool ok, qint64 version) {
        if (ok && live) live->patchServerRow(id, server, version, [text](auto& sp) { sp.description = text; });
      });
      if (server.isEmpty()) dlg.setProjects(host.projectList);
    });
    QObject::connect(&dlg, &ProjectsDialog::keywordsRequested, w.window,
                     [this, &dlg](const QString& id, const QString& server, const QStringList& keywords) {
      QPointer<ProjectsDialog> live(&dlg);
      setProjectKeywordsById(id, server, keywords, [live, id, server, keywords](bool ok, qint64 version) {
        if (ok && live) live->patchServerRow(id, server, version, [keywords](auto& sp) { sp.keywords = keywords; });
      });
      if (server.isEmpty()) dlg.setProjects(host.projectList);
    });
    // "Set expiration" / "Open in another app": the list stays up.
    const QString botUser = w.settings.telegramBotUsername.trimmed();
    const bool browserTarget = !w.settings.browserBaseUrl.trimmed().isEmpty();
    dlg.setOpenInAvailable(browserTarget, browserTarget || !botUser.isEmpty());
    QObject::connect(&dlg, &ProjectsDialog::openInRequested, w.window, [this](const QString& id, const QString& serverUrl,
                     const QRect& closeRect) { openInAnotherAppFor(id, serverUrl, closeRect); });
    host.copy.wireProjectsList(dlg);   // "Make a copy" (app/project/copy/ProjectCopyFlow.cpp)
    QObject::connect(&dlg, &ProjectsDialog::expirationRequested, w.window,
                     [this, &dlg](const QString& id, long long expiresAt, const QString& period,
                                  bool autoRefresh) {
      Project* pr = host.findProject(id.toStdString());
      if (!pr) return;
      pr->meta.expiresAt = expiresAt;
      pr->meta.refreshPeriod = period.toStdString();
      pr->meta.autoRefresh = autoRefresh;
      SharedState::instance().saveProjects(w.window);
      dlg.setProjects(host.projectList);
      const QString shown = support::shortName(QString::fromStdString(pr->meta.name));
      w.notify->success(expiresAt == 0 ? QString("\"%1\" is kept forever").arg(shown)
                                               : QString("\"%1\" expiration updated").arg(shown));
    });
  }

  // Blank image raises its dialog over this window, grown out of the button (browser projects-blank-image).
  void ProjectFlows::wireProjectsBlank(ProjectsDialog& dlg, const std::function<bool()>& unsavedSession) {
    QObject::connect(&dlg, &ProjectsDialog::blankRequested, w.window, [this, &dlg, unsavedSession](const QRect& from) {
      QPointer<ProjectsDialog> live(&dlg);
      w.pop.dialogAnchor.clear();
      w.pop.dialogAnchorRect = from;
      const quint64 before = w.canvas->pictureGeneration();
      w.newBlankImage();
      w.pop.dialogAnchorRect = QRect();
      if (!live) return;
      // Created: both windows go (browser parity); cancelled, the list is back as it was.
      if (w.canvas->pictureGeneration() != before) { live->reject(); return; }
      live->setProjects(host.projectList, unsavedSession(), host.incognito);
    });
  }

}  // namespace stencil::gui
