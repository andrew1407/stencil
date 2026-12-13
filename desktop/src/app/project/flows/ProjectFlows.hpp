#pragma once
#include <QColor>
#include <QImage>
#include <QJsonObject>
#include <QRect>
#include <QString>
#include <functional>
#include <optional>

class QWidget;

namespace stencil::net {
  class ServerClient;
  struct ServerProject;
}

namespace stencil::gui {

  // What removing `n` projects says, from the projects window or the assistant (browser
  // core/project/transferController.js clearedToast).
  inline QString clearedToast(int n) {
    return n == 1 ? QStringLiteral("Project cleared") : QStringLiteral("Projects cleared");
  }

  class ProjectHost;
  struct ProjectWindow;
  class OpenInDialog;
  class ProjectsDialog;

  // The project flows behind the Projects window and the Project menu: open, create, rename and
  // erase a project, open a server project or a launch link, publish an incognito session, the
  // description / keywords windows, the project colour, and handing the session to another app.
  class ProjectFlows {
   public:
    ProjectFlows(ProjectHost& host, ProjectWindow& w) : host(host), w(w) {}

    void openProjects();
    void openProjectInNewWindow(const QString& id);
    void publishIncognitoToServer(const QString& serverUrl);
    bool openProjectByName(const QString& name);
    void openDescription();
    void openKeywords();
    void newProjectFromCanvas();
    void createProject(const QString& name);
    // Browser twin: core/remote/link.js createRemoteProject.
    void createServerProject(const QString& serverUrl, const QString& name,
                             std::function<void()> onLinked = {});
    void clearCurrentProject();
    // Browser ui/projects/closeProject.js: asks over `over` (the window when null), grown from
    // `from`, unless `ask` is false, then closes the project this window holds; it stays in Projects.
    void closeActiveProject(QWidget* over = nullptr, const QRect& from = QRect(), bool ask = true);
    // The projects list's drag targets here: the window's zones, and Close for the open project.
    void wireProjectsDrag(ProjectsDialog& dlg, const std::function<bool()>& unsavedSession);
    // Its stay-open requests: the dialog confirms in place, the window acts and repaints it.
    void wireProjectsRequests(ProjectsDialog& dlg, const std::function<bool()>& unsavedSession);
    void wireProjectsRemoval(ProjectsDialog& dlg, const std::function<bool()>& unsavedSession);
    void wireProjectsBlank(ProjectsDialog& dlg, const std::function<bool()>& unsavedSession);
    // The editor emptied at once, as every programmatic caller needs (a plan's CLEAR, a delete, a pairing).
    void resetToBlankEditor();
    // The user's own Clear or Close: the selected-line bar leaves first, then the picture; the window's
    // close lands a clear still waiting (flushPendingClear).
    void leaveToBlankEditor();
    void flushPendingClear();
    void clearCanvasPicture(bool reduced);   // the picture's exit and the canvas emptied
    // `version` is the one a link named: once the open lands, a newer one on the server reloads.
    void openServerProject(const QString& serverUrl, const QString& id, bool silent = false,
                           bool link = true, qint64 version = 0);
    void openServerLaunch(const QString& serverUrl, const QString& id, bool incognito, qint64 version = 0);
    // What the confirm says a link does to an origin no saved row names; `message` carries %1 for the url.
    struct ConnectIntent { QString title, message; };
    static ConnectIntent connectIntent();
    static ConnectIntent openProjectIntent();
    // A launch URI's `connect=`: the link's token, else the saved one, else a minted session; an
    // origin no saved row names asks first. `then` runs with the normalized url once connected.
    void connectLaunch(const QString& serverUrl, const QString& token,
                       std::function<void(const QString& url)> then = nullptr,
                       const ConnectIntent& intent = connectIntent());
    // Browser openInModal.js, for the current session.
    void openInAnotherApp();
    void openInAnotherAppFor(const QString& id, const QString& serverUrl, const QRect& closeRect);
    struct OpenInSource {
      QString serverUrl, serverId;
      qint64 version = 0;
      QImage image;
      QString name, source, resource;
      QJsonObject layout;
      bool startIncognito = false;
    };
    void dispatchOpenIn(const OpenInSource& src, bool browserAvailable, bool telegramAvailable,
                        const std::function<int(OpenInDialog&)>& run);
    // The live session as a hand-off source, and the browser link for one; the console's `/browser`
    // takes the session's own link, or the reason there is none.
    OpenInSource liveOpenInSource() const;
    QString browserLaunchUrl(const OpenInSource& src, bool incognito) const;
    QString browserLaunchUrl(bool incognito, QString* err) const;
    void adoptServerLayoutMeta(const QJsonObject& layout);
    // A peer's layout over the picture already held, as one undo step; false for a layout with no crop.
    bool applyServerLayoutInPlace(const QJsonObject& layout);
    void eraseLocalProject(const QString& id);
    // A project leaving this computer leaves a pairing's share with it: every guest is sent `deleted` (§6).
    void unshareLocal(const QString& id);
    void sweepExpiredProjects();

    // Browser modal.js.
    void openConnections();
    // Version-guarded PUT; a 409 surfaces "edited elsewhere" and leaves the link untouched.
    void saveToServer();

    QString activeProjectColor() const;
    QString currentProjectColor() const;
    QColor projectNameColor() const;   // its own colour, else the neutral grey the name is painted in
    void chooseProjectColor();
    void showProjectColorMenu();
    void setActiveProjectColor(const QString& color);
    void setActiveBlankColor();
    void applyBlankColor(const QColor& c);
    bool renameProjectById(const QString& id, const QString& name);
    // The Projects row menu's edits; `serverUrl` empty for a local row, whose `landed` never runs.
    using MetaLanded = std::function<void(bool ok, qint64 version)>;
    void setProjectDescriptionById(const QString& id, const QString& serverUrl, const QString& text,
                                   MetaLanded landed = {});
    void setProjectKeywordsById(const QString& id, const QString& serverUrl, const QStringList& keywords,
                                MetaLanded landed = {});
    void setProjectColorById(const QString& id, const QString& serverUrl, const QString& color,
                             std::function<void(bool ok)> done = {});
    std::optional<QString> normalizeProjectColor(const QString& color) const;

   private:
    // One openServerProject call; `seq` is its reload ticket (ProjectFlowsServer.cpp).
    // What the Projects window came back with, run once it closed; the batch import and the colour PUT
    // answer after `dlg` is gone, so they hold their selection by value.
    void runProjectsAction(ProjectsDialog& dlg);
    void copyServerBatchToLocal(const ProjectsDialog& dlg);
    void applyProjectColor(const QString& id, const QString& serverUrl, const QString& color);
    // saveToServer's conflict re-read folding the server's lines (and filter) in, and its outcome toast.
    void mergeServerLayout(const QJsonObject& srvLayout);
    void reportServerSave(bool committed, bool failed, const QString& error, const QString& name, const QString& addr);
    struct ServerOpen { QString serverUrl, id; bool silent, link; qint64 version; int seq; };
    // What landing it does after the picture and lines: the origin, the link, the fit, the chat and the toast.
    void adoptServerProject(const ServerOpen& open, const stencil::net::ServerProject& meta, bool newOriginal);
    void restoreServerChat(const ServerOpen& open);
    // The OS launcher's argv tolerates far less than an in-page URL: an inline link past the cap is
    // refused, a large one warned about; a server reference is always small.
    enum class LaunchFit { OK, LARGE, REFUSE };
    static LaunchFit launchUrlFit(const QString& url, bool serverProject);
    using MetaPut = std::function<void(stencil::net::ServerClient*, qint64, std::function<void(bool, qint64, bool)>)>;
    // A local row's store edit, or a server row's PUT; `what` names the toasts.
    void setProjectMetaById(const QString& id, const QString& serverUrl, const QString& what, bool cleared,
                            const std::function<bool()>& applyLocal, MetaPut put, MetaLanded landed);
    // The server row's PUT, version-guarded with the meta retries; `saved` overrides "<what> saved".
    void putServerMeta(const QString& serverUrl, const QString& id, const QString& what, MetaPut put,
                       const QString& saved = {}, MetaLanded landed = {});
    void detachEditor();
    // Takes the pending clear out of `pendingClear`, then runs it.
    void runPendingClear(bool now);

    ProjectHost& host;
    ProjectWindow& w;
    std::function<void(bool now)> pendingClear;
  };

}  // namespace stencil::gui
