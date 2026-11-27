// The suite's Editor: the push hook is a guarded layout PUT whose 409 re-reads the peer's layout
// and unions its lines in (saveToServer's loop), the reload hook adopts the record and its layout
// (openServerProject's), so the sync controller drives them exactly as it drives a window.
#include "pairSessionParts.hpp"

#include <QJsonDocument>

namespace pairsession {

  namespace {
    QString keyOf(const QJsonValue& v) {
      return QString::fromUtf8(QJsonDocument(v.toObject()).toJson(QJsonDocument::Compact));
    }
  }  // namespace

  Editor::Editor(QObject* owner) {
    mgr = session.ensureConnections(owner);
    const stencil::gui::RemoteSyncController::Hooks hooks{
        [] { return true; },
        [] { return false; },
        [this] { push(); },
        [this](const QString&, const QString&, bool) { reload(); },
        [] {},
        [](std::function<void()> done) { done(); },
    };
    sync = std::make_unique<stencil::gui::RemoteSyncController>(nullptr, &session, &reloading, &pushing,
                                                                &planRunning, hooks);
  }

  bool Editor::has(const QString& tag) const {
    for (const QJsonValue& v : lines)
      if (v.toObject().value("tag").toString() == tag) return true;
    return false;
  }

  void Editor::edit(const QString& tag) {
    lines.append(line(tag));
    sync->scheduleRemotePush();
  }

  void Editor::bindTo(const QString& address, const QString& id) {
    ServerClient* c = mgr->find(address);
    if (!c) return;
    bool done = false;
    c->getProjectAsync(id, [this, address, id, &done](bool ok, stencil::net::ServerProject meta, QJsonObject layout) {
      if (ok) {
        lines = layout.value("lines").toArray();
        session.getLink().bind(address, id, meta.name, meta.color, meta.version);
      }
      done = true;
    });
    pumpUntil([&done] { return done; });
    sync->startRemotePoll();
  }

  void Editor::push() {
    ServerClient* c = client();
    if (!c) return sync->pushFinished();
    pushing = true;
    ++pushes;
    const QString id = session.id();
    auto winner = std::make_shared<qint64>(session.version());
    ServerClient::runGuardedWriteAsync(
        6, session.version(),
        [this, c, id, winner](qint64 version, std::function<void(ServerClient::GuardOutcome)> cb) {
          c->updateProjectAsync(id, QString(), QJsonObject{{"lines", lines}}, version,
                                [this, cb, winner](bool ok, qint64 nv, bool conflict) {
                                  if (ok) *winner = nv;
                                  if (conflict) ++conflicts;
                                  cb(ok ? ServerClient::GuardOutcome::COMMITTED
                                        : conflict ? ServerClient::GuardOutcome::CONFLICT
                                                   : ServerClient::GuardOutcome::FAILED);
                                });
        },
        [this, c, id](qint64, std::function<void(bool, qint64)> cb) {
          c->getProjectAsync(id, [this, cb](bool ok, stencil::net::ServerProject meta, QJsonObject layout) {
            if (!ok) return cb(false, 0);
            QJsonArray merged = layout.value("lines").toArray();
            QSet<QString> seen;
            for (const QJsonValue& v : merged) seen.insert(keyOf(v));
            for (const QJsonValue& v : lines)
              if (!seen.contains(keyOf(v))) merged.append(v);
            lines = merged;
            cb(true, meta.version);
          });
        },
        [this, winner](ServerClient::GuardOutcome o) {
          if (o == ServerClient::GuardOutcome::COMMITTED) session.getLink().version = *winner;
          pushing = false;
          sync->pushFinished();
        });
  }

  void Editor::reload() {
    ServerClient* c = client();
    if (!c) return;
    reloading = true;
    c->getProjectAsync(session.id(), [this](bool ok, stencil::net::ServerProject meta, QJsonObject layout) {
      if (ok) {
        lines = layout.value("lines").toArray();
        session.getLink().version = meta.version;
        ++reloads;
      }
      reloading = false;
    });
  }

}  // namespace pairsession
