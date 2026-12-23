// MainWindow construction, phase 4 of 4: controllers, then persisted state. Order is pinned; see
// WindowAssembly.cpp.
#include "MainWindow.hpp"
#include "PairController.hpp"
#include "ProjectTitleController.hpp"
#include "WindowAssembly.hpp"
#include "ChatSessionController.hpp"
#include "SelectionPanel.hpp"
#include "mainWindowShared.hpp"   // fetchUrlBytesAsync, TOOLBAR_LAYOUT_VERSION
#include "Notifications.hpp"
#include "RemoteSession.hpp"
#include "RemoteSyncController.hpp"
#include "ServerClient.hpp"
#include "ProjectTransferController.hpp"
#include "StencilFileSync.hpp"
#include "SiblingWindows.hpp"
#include "SharedState.hpp"
#include "lookFields.hpp"
#include "SettingsDialog.hpp"
#include "../../support/look/LookRooms.hpp"
#include "ProjectsDialog.hpp"
#include "PairTarget.hpp"
#include "PairWindows.hpp"
#include <QStyleHints>
#include <QToolBar>

namespace stencil::gui {

  void WindowAssembly::setupSyncControllers() {
    w.projectTitle = std::make_unique<ProjectTitleController>(
        &w, w.canvas, w.scroll, w.projectHost.incognito, w.projectHost.activeProjectId, w.nameBar, w.acts, w.remote, w.notify, w.settings,
        ProjectTitleController::Hooks{
            [this] { return w.projectHost.activeProjectName(); },
            [this](const QString& name, const QString& exceptId) {
              const auto check = w.projectHost.checkProjectName(name, exceptId);
              return ProjectTitleController::NameCheck{check.ok, QString::fromStdString(check.reason)};
            },
            [this](const QString& id, const QString& name) { return w.projectHost.flows.renameProjectById(id, name); },
            [this] { return w.projectHost.flows.currentProjectColor(); },
            [this] { return w.projectHost.docSource.blankColor; },
            [this](QToolButton* btn, const QColor& color) { w.updateColorSwatch(btn, color); },
            [this] { return w.painted.dark; },
            [this] { w.updateImageSizeInfo(); },
            [this] { return w.pairing && w.pairing->hostsAt(w.remote.session->getLink().address); },
            [this](const QString& url) { return pairTarget::hostBadgeLabel(w.pairing.get(), url); },
            [this] { return !w.viewerRefusal(true).isEmpty(); },
        });
    w.session.attach(&w, [this] { w.saveSessionNow(); }, [this] { w.parts.persistence.saveActiveProjectView(); });
    // Owns the debounce/poll/reload timers and the LiveFeed; the reentrancy flags and async save/open are hooks.
    w.remoteSync = std::make_unique<RemoteSyncController>(
        &w, w.remote.session, &w.remote.reloading, &w.remote.pushing, &w.chatSession->planRunning,
        RemoteSyncController::Hooks{
            [this] { return w.settings.syncToServer; },
            [this] { return w.projectHost.incognito; },
            [this] { w.projectHost.flows.saveToServer(); },
            [this](const QString& a, const QString& i, bool s) { w.projectHost.flows.openServerProject(a, i, s); },
            [this] {
              if (stencil::net::ServerClient::isPairAddress(w.remote.session->getLink().address)) return;   // PairLinks::drop
              w.projectHost.flows.resetToBlankEditor();
              w.projectTitle->updateProjectTitle();
              w.notify->info(QStringLiteral("This server project was deleted"));
            },
            [this](std::function<void()> done) { w.parts.persistence.uploadServerResult(std::move(done)); },
        });
    w.parts.pair.setup();
    PairWindows::attach(w.pairing.get(), &w, [this] { return w.projectHost.activeProjectName(); });
    w.projectTransfer = std::make_unique<ProjectTransferController>(
        w.notify, w.canvas, &w.settings, &w.projectHost.projectsStore, &w.projectHost.projectList,
        ProjectTransferController::Hooks{
            [this] { return w.remote.conns(); },
            [this](const std::string& id) { return w.projectHost.findProject(id); },
            [this] { return w.currentLayoutMeta(); },
            [this](const QString& url, std::function<void(QByteArray)> done) {
              fetchUrlBytesAsync(&w, url, std::move(done));
            },
            [this] { return w.projectHost.activeProjectId; },
            [this] { return w.remote.session->getLink().address; },
            [this] { return w.remote.session->getLink().id; },
            [this](const QString& serverUrl, const QString& newId, const QString& name, const QString& color, qint64 version) {
              w.projectHost.activeProjectId.clear();
              w.remote.session->getLink().bind(serverUrl, newId, name, color, version);
              w.remoteSync->startRemotePoll();
              w.projectTitle->updateProjectTitle();
            },
            [this](const QString& id, bool animate, std::function<void()> then) {
              if (!w.projectHost.loadProjectIntoCanvas(id, animate, [then](bool) { then(); })) then();
            },
            [this] { w.refreshActions(); SiblingWindows::refreshDockMenu(w.projectHost.projectList); },
            [this](const QString& l, const QString& url, const QString& id) { if (w.pairing) w.pairing->links.note(l, url, id); },
            [this](const QString& url) { return pairTarget::viewerRefusal(w.pairing.get(), url); },
        });
    w.stencilSync = std::make_unique<StencilFileSync>(
        &w, w.notify,
        StencilFileSync::Hooks{
            [this] { return w.buildStencilBytes(); },
            [this](const QByteArray& text, bool merge) { w.parts.persistence.applyStencilExternal(text, merge); },
            [this](bool linked) {
              if (w.acts.stencilLiveSync) w.acts.stencilLiveSync->setEnabled(linked);
              if (w.acts.deleteProjectFile) w.acts.deleteProjectFile->setEnabled(linked);
              // The registry row carries the link, so the CLI's /desktopsync can offer the file.
              Project* pr = w.projectHost.findProject(w.projectHost.activeProjectId.toStdString());
              const QString path = linked ? w.stencilSync->linkedPath() : QString();
              if (!pr || pr->linkedFile == path) return;
              pr->linkedFile = path;
              SharedState::instance().saveProjects(&w);
            },
        });
  }

  // A sibling's save: its shared settings, and its look too while the windows are synced (Settings::syncVisuals).
  void WindowAssembly::followShared(const Settings& s) {
    Settings next = s;
    next.imageFilter = w.settings.imageFilter;
    next.filterColor = w.settings.filterColor;
    next.windowState = w.settings.windowState;
    if (!s.syncVisuals) copyLook(next, w.settings);
    const support::LookScope scope(&w);
    const bool isMoved = support::LookRooms::takeMoved(&w);
    w.applySettings(next, false);
    if (isMoved) w.parts.theme.dressMoved();
    for (SettingsDialog* dlg : w.findChildren<SettingsDialog*>()) dlg->follow(w.settings);
  }

  void WindowAssembly::restorePersistedState(bool restoreLast) {
    // The first window reads the files, a sibling shares them; a sibling's save re-applies its
    // settings here (this window keeps its own picture filter and layout) and repaints Projects.
    if (SiblingWindows::openCount() == 0) SharedState::instance().load();
    SiblingWindows::noteOpened(&w);
    w.settings = SharedState::instance().getSettings();
    SharedState::instance().enter(&w, w.settings);
    QObject::connect(&SharedState::instance(), &SharedState::settingsChanged, &w,
                     [this](const Settings& s, QObject* source) {
                       if (source != &w) followShared(s);
                     });
    QObject::connect(&SharedState::instance(), &SharedState::projectsChanged, &w, [this](QObject* source) {
      if (source == &w) return;
      w.refreshActions();
      for (ProjectsDialog* dlg : w.findChildren<ProjectsDialog*>()) dlg->setProjects(w.projectHost.projectList);
    });
    // The filter/tint and the compare view never carry over an app relaunch (a .stencil round-trip
    // still keeps them); reset before applySettings.
    w.settings.imageFilter = Settings{}.imageFilter;
    w.settings.filterColor = Settings{}.filterColor;
    w.applySettings(w.settings, false);
    if (restoreLast) w.parts.persistence.restoreSession();  // skipped for a blank incognito editor
    w.parts.theme.restoreSkin();
    // isHidden(), not isVisible(): the window is not shown yet, so isVisible() is false for every
    // child. The panel reopens at the browser's default width, deferred - resizeDocks needs layout.
    {
      const QPointer<QDockWidget> panel(w.selPanel);
      QTimer::singleShot(0, &w, [this, panel] {
        if (panel && !panel->isHidden())
          w.editor->resizeDocks({panel.data()}, {w.panelSlide.DEFAULT_WIDTH}, Qt::Horizontal);
      });
    }
    if (!w.settings.windowState.isEmpty()) {
      // Versioned: a state saved against a different toolbar set restores stale row breaks. Bump
      // on every restructure.
      w.editor->restoreState(QByteArray::fromBase64(w.settings.windowState.toLatin1()), TOOLBAR_LAYOUT_VERSION);
      for (QToolBar* tb : w.findChildren<QToolBar*>()) tb->setVisible(true);
      if (w.acts.panel) {
        QSignalBlocker b(w.acts.panel);
        w.acts.panel->setChecked(!w.selPanel->isHidden());
      }
      w.parts.dockChrome.updatePanelReopenButton();
      // The chat dock is session-transient (browser parity): boots hidden at its default
      // placement.
      if (w.chatDock->isFloating()) w.chatDock->setFloating(false);
      w.addDockWidget(Qt::LeftDockWidgetArea, w.chatDock);
      w.chatDock->hide();
      if (w.acts.chat) {
        QSignalBlocker b(w.acts.chat);
        w.acts.chat->setChecked(false);
      }
    }
    // Deferred so the window paints before the synchronous REST handshakes run.
    if (restoreLast)
      QTimer::singleShot(0, &w, [this] { w.parts.persistence.autoConnectServers(); });
    w.refreshActions();
    w.onSelectionChanged();
    w.updateStatusIdle();
    SiblingWindows::refreshDockMenu(w.projectHost.projectList);  // macOS Dock menu (no-op elsewhere)

    // Follow the OS scheme only in "system" mode. macOS re-announces the scheme as the app comes back
    // to the front, and a Linux desktop probe answers late: only a real flip re-themes.
    const auto follow = [this] {
      const support::LookScope scope(&w);
      if (w.settings.themeMode == "system" &&
          support::forcedDark().value_or(resolveDark(w.settings.themeMode)) != w.painted.dark)
        w.applyTheme();
    };
    QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, &w, [follow](Qt::ColorScheme) { follow(); });
    systemSchemeLearned().listen(&w, follow);
  }

}  // namespace stencil::gui
