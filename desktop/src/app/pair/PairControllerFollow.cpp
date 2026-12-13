// PairController's following (contracts/pair §6a): the host shares what its editor opens and leads
// its guests there; a guest follows. The editor relinks through the host's own responder while it
// shows a shared project. Browser twin: browser/js/net/pair/controller.js (follow, #share, #relink).
#include "PairController.hpp"
#include "ServerClient.hpp"

namespace stencil::gui {

  namespace pair = stencil::net::pair;

  PairFollow* PairController::makeFollow() {
    return new PairFollow(PairFollow::Hooks{
        [this] { return current.data(); },
        [this] { return h.activeProjectId ? h.activeProjectId() : QString(); },
        [this] { return h.hasWork && h.hasWork(); },
        [this](const QString& address) {
          return h.linkAddress && h.linkId && h.linkAddress() == address ? h.linkId() : QString();
        },
        [this](const QString& id) { shareEntry(id); },
        [this](const QString& id) {
          QJsonObject project;
          QJsonValue layout;
          return current && current->store() && current->store()->get(id, project, layout)
                     ? project.value("name").toString() : QString();
        },
        [this](const QString& host, const QString& name) { return !h.confirmFollow || h.confirmFollow(host, name); },
        [this](const QString& address, const QString& id, const QString&) { if (h.openRemote) h.openRemote(address, id); },
        [this] { if (h.clearEditor) h.clearEditor(); },
    }, this);
  }

  void PairController::relink(const QString& id) {
    pair::PairHostStore* store = current ? current->store() : nullptr;
    if (id.isEmpty() || !store || !store->has(id) || relinkedId == id || !h.relink) return;
    relinkedId = id;
    h.relink(current->getAddress(), id, store->version(id));
  }

  bool PairController::shareEntry(const QString& id) {
    if (!current || current->getRole() != pair::PairSession::Role::HOST || !isActive()) return true;
    const auto e = h.entryOf ? h.entryOf(id) : std::nullopt;
    if (!e) return true;
    const bool shared = current->share(*e);
    if (shared) relink(h.activeProjectId ? h.activeProjectId() : QString());
    emit changed();
    return shared;
  }

  // A project whose record is over caps.maxRecordBytes is refused, saying so, and nothing is shared (§6).
  void PairController::share(const QString& id) {
    if (!shareEntry(id)) {
      const qint64 cap = current && current->store() ? current->store()->caps().maxRecordBytes : pair::config().caps.maxRecordBytes;
      emit notice(tr("Couldn't share — its details are over the %1 bytes a shared project may hold").arg(cap), QStringLiteral("fail"));
      return;
    }
    follower->lead(false);
  }

  void PairController::unshare(const QString& id) {
    if (!current || !current->unshare(id)) return;
    if (relinkedId == id) {
      relinkedId.clear();
      if (h.unlink) h.unlink(id);
    }
    emit changed();
    follower->lead(false);
  }

  void PairController::localMetaChanged(const QString& id) {
    pair::PairHostStore* store = current && current->getRole() == pair::PairSession::Role::HOST ? current->store() : nullptr;
    QJsonObject project;
    QJsonValue layout;
    if (!store || !h.metaOf || !store->get(id, project, layout)) return;
    QJsonObject patch;
    const QJsonObject meta = h.metaOf(id);
    for (auto it = meta.begin(); it != meta.end(); ++it) {
      const bool unset = (it->isString() && it->toString().isEmpty()) || (it->isArray() && it->toArray().isEmpty());
      if (project.contains(it.key()) ? project.value(it.key()) != it.value() : !unset) patch.insert(it.key(), it.value());
    }
    if (patch.isEmpty()) return;   // nothing new: no event, no echo
    // §1: through the host's own guest and its responder, as every write to a shared project goes.
    if (stencil::net::ServerClient* own = current->ownClient())
      own->updateProjectFieldsAsync(id, patch, store->version(id), [](bool, qint64, bool) {});
  }

  void PairController::editorMoved() {
    if (!current || current->getRole() != pair::PairSession::Role::HOST || !isActive()) return;
    const QString id = h.activeProjectId ? h.activeProjectId() : QString();
    if (id == shownId) return;
    shownId = id;
    relinkedId.clear();
    relink(id);
    follower->lead();
  }

}  // namespace stencil::gui
