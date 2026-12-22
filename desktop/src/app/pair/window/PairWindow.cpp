// PairWindow (PairWindow.hpp): the PairController's hooks, a guest's end letting go of the host's work, and the
// Pairing window. Browser twins: browser/js/net/pair/entries.js (a local project as a share entry; the backing
// is PairWindowBacking.cpp) and guestEnd.js.
#include "PairWindow.hpp"
#include "MainWindow.hpp"
#include "CanvasWidget.hpp"
#include "Notifications.hpp"
#include "PairController.hpp"
#include "PairDialog.hpp"
#include "PairTarget.hpp"
#include "PairWindows.hpp"
#include "ProjectTitleController.hpp"
#include "pairWindowState.hpp"
#include "RemoteSyncController.hpp"
#include "ServerClient.hpp"
#include "SharedState.hpp"
#include "SiblingWindows.hpp"
#include "fileBytes.hpp"

#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QSysInfo>
#include <memory>
#include <utility>

namespace stencil::gui {

  namespace pair = stencil::net::pair;

  namespace {
    QJsonObject recordOf(const core::ProjectMeta& m) {
      QJsonArray keywords;
      for (const std::string& k : m.keywords) keywords.append(QString::fromStdString(k));
      return {{"id", QString::fromStdString(m.id)}, {"name", QString::fromStdString(m.name)},
              {"createdAt", double(m.createdAt)}, {"updatedAt", double(m.updatedAt)},
              {"hasImage", m.hasImage}, {"imageW", m.imageW}, {"imageH", m.imageH},
              {"color", QString::fromStdString(m.color)}, {"description", QString::fromStdString(m.description)},
              {"keywords", keywords}, {"blankColor", QString::fromStdString(m.blankColor)}};
    }

    // The editor's state as the local project's: what a pairing accepted outlives it.
    void keepCanvasIn(Project& p, const CanvasWidget& canvas) {
      p.lines = canvas.allLines();
      p.cropRect = canvas.getCropRect();
      p.rotationQuarters = canvas.getRotationQuarters();
      p.mirrored = canvas.getMirrored();
      p.imageTurn = canvas.getImageTurn();
      p.meta.updatedAt = QDateTime::currentMSecsSinceEpoch();
    }

    bool askToFollow(QWidget* over, const QString& host, const QString& name) {
      ConfirmSpec spec;
      spec.title = MainWindow::tr("Follow the host");
      spec.titleIcon = QStringLiteral("peers");
      spec.message = MainWindow::tr("“%1” is editing “%2”. Open it here?").arg(host, name);
      spec.confirmLabel = MainWindow::tr("Open");
      spec.confirmIcon = QStringLiteral("folder");
      spec.cancelLabel = MainWindow::tr("Keep mine");
      return confirmModal(over, spec);
    }

    QString stoppedSharing(bool own) {
      return own ? MainWindow::tr("The host stopped sharing this project — it stays here as your own")
                 : MainWindow::tr("The host stopped sharing this project");
    }

    QJsonObject metaFieldsOf(const Project* p) {
      if (!p) return QJsonObject();
      const QJsonObject r = recordOf(p->meta);
      return QJsonObject{{"name", r.value("name")}, {"color", r.value("color")},
                         {"description", r.value("description")}, {"keywords", r.value("keywords")}};
    }
  }  // namespace

  std::optional<pair::PairEntry> PairWindow::entryOf(const QString& id) {
    ProjectHost& projectHost = *hooks.projectHost;
    CanvasWidget* canvas = hooks.canvas();
    Project* p = projectHost.findProject(id.toStdString());
    if (!p) return std::nullopt;
    pair::PairEntry e{recordOf(p->meta), QJsonValue::Null, {}};
    QByteArray bytes;
    QString ext = QStringLiteral("png");
    if (id == projectHost.activeProjectId && canvas->hasImage()) {
      bytes = pngBytes(canvas->getImage());
      e.record.insert("imageW", canvas->imageWidth());
      e.record.insert("imageH", canvas->imageHeight());
      e.layout = fileStore::buildLayoutJson(canvas->imageWidth(), canvas->imageHeight(), canvas->allLines(),
                                            hooks.settings->imageFilter, hooks.settings->filterColor, canvas->getCropRect(),
                                            canvas->getRotationQuarters(), hooks.currentLayoutMeta());
    } else {
      QFile f(p->imagePath);
      if (f.open(QIODevice::ReadOnly)) bytes = f.readAll();
      if (!QFileInfo(p->imagePath).suffix().isEmpty()) ext = QFileInfo(p->imagePath).suffix().toLower();
      e.layout = fileStore::buildLayoutJson(p->meta.imageW, p->meta.imageH, p->lines, hooks.settings->imageFilter,
                                            hooks.settings->filterColor, p->cropRect, p->rotationQuarters,
                                            hooks.currentLayoutMeta(), p->mirrored, p->imageTurn);
    }
    if (!bytes.isEmpty()) {
      e.files.insert(QStringLiteral("original"), pair::PairFile{bytes, ext});
      e.record.insert("hasImage", true);
      e.record.insert("originalHash",
                      QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex()));
    }
    return e;
  }

  void PairWindow::setup() {
    // The pairing ended on a shared project: the editor is that local project again, as the pairing last accepted it.
    const auto keepPairedCanvas = [this](const QString& localId) {
      Project* p = hooks.projectHost->findProject(localId.toStdString());
      if (!p || hooks.projectHost->incognito) return;
      hooks.projectHost->activeProjectId = localId;
      keepCanvasIn(*p, *hooks.canvas());
      SharedState::instance().saveProjects(&w);
    };
    // What a guest lets go of the host's work: a whole pairing's at its end, or one project the host dropped.
    const auto applyEnd = [this, keepPairedCanvas](const GuestEnd& end) {
      if (end.unlink) hooks.remoteSync()->stopRemotePoll();
      if (end.unlink) hooks.remote->session->getLink().unbind();
      if (!end.keep.isEmpty()) keepPairedCanvas(end.keep);
      if (end.clear) hooks.projectHost->flows.resetToBlankEditor();
      hooks.refreshActions();
      SiblingWindows::refreshDockMenu(hooks.projectHost->projectList);
      hooks.projectTitle()->updateProjectTitle();
    };
    PairController::Hooks hk;
    hk.connections = [this] { return hooks.ensureConnections(); };
    hk.localName = [] { return pair::deviceName(QSysInfo::machineHostName()); };
    // What the editor shows: through the pairing its link names the shared project.
    hk.activeProjectId = [this] {
      const RemoteLink& l = hooks.remote->session->getLink();
      return net::ServerClient::isPairAddress(l.address) ? l.id : hooks.projectHost->activeProjectId;
    };
    hk.entryOf = [this](const QString& id) { return entryOf(id); };
    hk.backing = [this] { return backing(); };
    hk.relink = [this](const QString& address, const QString& id, qint64 version) {
      if (!net::ServerClient::isPairAddress(hooks.remote->session->getLink().address)) linkBeforePairing = hooks.remote->session->getLink();
      hooks.remote->session->getLink().bind(address, id, hooks.projectHost->activeProjectName(), QString(), version);
      hooks.remoteSync()->startRemotePoll();
      hooks.refreshActions();
    };
    hk.unlink = [this, keepPairedCanvas](const QString& localId) {
      hooks.remoteSync()->stopRemotePoll();
      const RemoteLink& paired = hooks.remote->session->getLink();
      const bool shown = (net::ServerClient::isPairAddress(paired.address) && paired.id == localId) ||
                         hooks.projectHost->activeProjectId == localId;
      hooks.remote->session->getLink() = linkBeforePairing;
      if (shown) keepPairedCanvas(localId);
      if (!linkBeforePairing.address.isEmpty()) hooks.remoteSync()->startRemotePoll();
      hooks.refreshActions();
    };
    hk.linkAddress = [this] { return hooks.remote->session->getLink().address; };
    hk.linkId = [this] { return hooks.remote->session->getLink().id; };
    hk.hasWork = [this] { return hooks.canvas()->hasImage() || !hooks.projectHost->activeProjectId.isEmpty(); };
    hk.confirmFollow = [this](const QString& host, const QString& name) { return askToFollow(&w, host, name); };
    hk.openRemote = [this](const QString& address, const QString& id) { hooks.projectHost->flows.openServerProject(address, id); };
    hk.clearEditor = [this] {
      hooks.remoteSync()->stopRemotePoll();
      hooks.projectHost->flows.resetToBlankEditor();
      hooks.refreshActions();
    };
    hk.metaOf = [this](const QString& id) { return metaFieldsOf(hooks.projectHost->findProject(id.toStdString())); };
    // The guest's own project saved to the host takes the canvas back; the host's work clears.
    hk.guestEnded = [this, applyEnd](const PairLinks& links) {
      applyEnd(links.guestEnd(hooks.remote->session->getLink().address, hooks.remote->session->getLink().id));
    };
    hk.hostDropped = [this, applyEnd](const QString&, const QString& id) {
      const GuestEnd end = controller()->links.drop(hooks.remote->session->getLink().address, hooks.remote->session->getLink().id, id);
      applyEnd(end);
      if (!end.keep.isEmpty() || end.clear) hooks.notify()->info(stoppedSharing(!end.keep.isEmpty()));
    };
    *hooks.pairing = std::make_unique<PairController>(&w, std::move(hk));
    QObject::connect(controller(), &PairController::notice, &w, [this](const QString& text, const QString& kind) {
      if (kind == QLatin1String("fail")) hooks.notify()->error(text);
      else if (kind == QLatin1String("info")) hooks.notify()->info(text);
      else hooks.notify()->success(text);
    });
    // §6b: made a viewer on the host's project, the editor drops its gesture and unsent edit and shows the host's.
    QObject::connect(controller(), &PairController::changed, &w, [this, was = std::make_shared<QString>()] {
      if (std::exchange(*was, controller()->state().access) == controller()->state().access || viewerRefusal().isEmpty()) return;
      hooks.canvas()->cancelGesture();
      hooks.remoteSync()->dropPendingWrites();
      hooks.projectHost->flows.openServerProject(hooks.remote->session->getLink().address, hooks.remote->session->getLink().id, /*silent=*/true);
    });
  }

  QString PairWindow::viewerRefusal(bool say) {
    if (!controller()) return QString();
    const QString why = pairTarget::viewerRefusal(controller(), hooks.remote->session->getLink().address);
    if (say && !why.isEmpty() && hooks.notify()) hooks.notify()->error(why);
    return why;
  }

  void PairWindow::openDialog() {
    QList<PairDialog::ShareRow> rows;
    for (const Project& p : hooks.projectHost->projectList) {
      const QString id = QString::fromStdString(p.meta.id);
      rows << PairDialog::ShareRow{id, QString::fromStdString(p.meta.name), id == hooks.projectHost->activeProjectId};
    }
    PairController* c = controller();
    PairDialog::Hooks hk;
    hk.state = [c] { return pairWindowState(*c); };
    hk.host = [c](const QStringList& ids, PairDialog::Done done) { c->host(ids, std::move(done)); };
    hk.share = [c](const QString& id, bool on) { if (on) c->share(id); else c->unshare(id); };
    hk.invite = [c](PairDialog::Made done) { c->invite(std::move(done)); };
    hk.letIn = [c](int id, const QString& code, PairDialog::Done done) { c->letIn(id, code, std::move(done)); };
    hk.cancelInvite = [c](int id) { c->cancelInvite(id); };
    hk.inviteOpen = [c](int id) { return c->inviteOpen(id); };
    hk.join = [c](const QString& code, PairDialog::Done answered, PairDialog::Done joined) {
      c->joinCode(code, std::move(answered), std::move(joined));
    };
    hk.leave = [c] { c->leave(); };
    hk.advanced = pairAdvancedHooks(c);
    hk.setFollow = [c](bool on) { c->setFollowing(on); };
    hk.setChatShare = [c](bool on) { c->setChatShare(on); };
    hk.removeGuest = [c](int id) { c->removeGuest(id); };
    hk.setGuestAccess = [c](int id, const QString& access) { c->setGuestAccess(id, access); };
    hk.setInviteAccess = [c](int id, const QString& access) { c->setInviteAccess(id, access); };
    if (c->windows) hk.windows = c->windows->sectionHooks();
    PairDialog dlg(std::move(hk), rows, &w);
    QObject::connect(c, &PairController::changed, &dlg, &PairDialog::refresh);
    QObject::connect(&dlg, &PairDialog::noticed, &w, [this](const QString& text) { hooks.notify()->success(text); });
    QObject::connect(&TurnLogin::instance(), &TurnLogin::changed, &dlg, &PairDialog::refresh);
    hooks.execMaybePopover(dlg, hooks.acts->pair);
  }

}  // namespace stencil::gui
